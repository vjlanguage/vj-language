//! Cranelift native baseline for the checked typed CFG.
//!
//! Lowering admits only supported checked-CFG behavior and rejects unsupported
//! forms before execution. Runtime-owned activation frames retain liveness-
//! selected values across suspensions and async-call handoffs; checked record
//! layouts govern proven inline-frame paths. Native execution does not fall
//! back to the interpreter.

#![allow(unsafe_code)]

use crate::cfg_ir::{
    CfgBlockId, CfgInstruction, CfgInstructionKind, CfgLiteral, CfgTerminator, CfgValueId,
    LocalSlotId, TypedCfgFunction, TypedCfgProgram,
};
#[cfg(not(feature = "solution-native-baseline"))]
use crate::cfg_liveness::analyze_cfg_async_liveness;
use crate::cfg_liveness::{
    CfgCallContinuationLiveness, CfgFunctionIdentity, CfgSafepointLiveness, CfgSuspensionLiveness,
    instruction_may_safepoint, instruction_uses, terminator_uses,
};
#[cfg(feature = "solution-native-baseline")]
use crate::cfg_liveness::{CfgFunctionLiveness, analyze_cfg_function_liveness};
use crate::constant_analysis::ConstantValue;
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
use crate::typed_hir::ClosureCodeId;
use crate::types::{BuiltinType, ExternalNominalLayout, TypeKind};
#[cfg(all(
    feature = "solution-native-baseline",
    feature = "execution-diagnostics"
))]
use cranelift_codegen::binemit::Reloc;
use cranelift_codegen::ir::condcodes::{FloatCC, IntCC};
use cranelift_codegen::ir::{
    AbiParam, Block, BlockArg, Function, InstBuilder, MemFlagsData, StackSlotData, StackSlotKind,
    types,
};
use cranelift_codegen::settings::Configurable;
use cranelift_frontend::{FunctionBuilder, FunctionBuilderContext, Variable};
use cranelift_jit::{JITBuilder, JITModule};
use cranelift_module::{FuncId, Linkage, Module, default_libcall_names};
use std::collections::{HashMap, HashSet};
use std::ffi::c_void;
use std::panic::{AssertUnwindSafe, catch_unwind};
use std::sync::Arc;

type NativeFrameEnter = unsafe extern "C" fn(*mut NativeRuntimeContext) -> i32;
type NativeFrameLeave = unsafe extern "C" fn(*mut NativeRuntimeContext);
type NativeSuspend = unsafe extern "C" fn(*mut NativeRuntimeContext, i64, u32, u32) -> i32;
type NativeResumeValue = unsafe extern "C" fn(*mut NativeRuntimeContext, u32, u32) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeStringLiteral = unsafe extern "C" fn(*mut NativeRuntimeContext, *const u8, u64) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeStringConcat = unsafe extern "C" fn(*mut NativeRuntimeContext, i64, i64) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeIntegerDivision = unsafe extern "C" fn(*mut NativeRuntimeContext, i64, i64, u32) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeOptionalIntUnwrap = unsafe extern "C" fn(*mut NativeRuntimeContext, i64) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeOptionalIntWrap = unsafe extern "C" fn(*mut NativeRuntimeContext, i64) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeStringCompare = unsafe extern "C" fn(*mut NativeRuntimeContext, i64, i64) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeIntArrayLiteral =
    unsafe extern "C" fn(*mut NativeRuntimeContext, *const VjValue, u64) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeIntArrayIndex = unsafe extern "C" fn(*mut NativeRuntimeContext, i64, i64) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeStringArrayLiteral =
    unsafe extern "C" fn(*mut NativeRuntimeContext, u32, *const VjValue, u64) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeStringArrayIndex = unsafe extern "C" fn(*mut NativeRuntimeContext, i64, i64, u32) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeArrayLength = unsafe extern "C" fn(*mut NativeRuntimeContext, i64, u32) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeValueArrayLiteral =
    unsafe extern "C" fn(*mut NativeRuntimeContext, u32, *const VjValue, u64) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeValueArrayIndex = unsafe extern "C" fn(*mut NativeRuntimeContext, i64, i64, u32) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeStructLiteral = unsafe extern "C" fn(
    *mut NativeRuntimeContext,
    u32,
    u32,
    u32,
    *const NativeStructField,
    u64,
) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeStructFieldAccess =
    unsafe extern "C" fn(*mut NativeRuntimeContext, i64, u32, u32, u32, u32, u32) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeStructFieldsAccess = unsafe extern "C" fn(
    *mut NativeRuntimeContext,
    i64,
    *const NativeStructFieldRead,
    u64,
    *mut VjValue,
) -> i32;
#[cfg(feature = "solution-native-baseline")]
type NativeStructFieldSet =
    unsafe extern "C" fn(*mut NativeRuntimeContext, i64, u32, u32, u32, u32, u32, u32, i64) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeEnumConstruct = unsafe extern "C" fn(
    *mut NativeRuntimeContext,
    u32,
    u32,
    u32,
    u32,
    *const NativeEnumPayload,
    u64,
) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeEnumTag = unsafe extern "C" fn(*mut NativeRuntimeContext, i64, u32, u32, u32) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeEnumPayloadAccess =
    unsafe extern "C" fn(*mut NativeRuntimeContext, i64, u32, u32, u32, u32, u32) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeStructArrayLiteral =
    unsafe extern "C" fn(*mut NativeRuntimeContext, u32, u32, u32, *const VjValue, u64) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeStructArrayIndex = unsafe extern "C" fn(*mut NativeRuntimeContext, i64, i64, u32) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeArrayAppend = unsafe extern "C" fn(*mut NativeRuntimeContext, i64, u32, u32, i64) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeArraySet =
    unsafe extern "C" fn(*mut NativeRuntimeContext, i64, i64, u32, u32, i64) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeClosureCreate = unsafe extern "C" fn(
    *mut NativeRuntimeContext,
    u32,
    u32,
    u32,
    *const NativeStructField,
    u64,
    u32,
) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeClosureCaptures =
    unsafe extern "C" fn(*mut NativeRuntimeContext, i64, u32, u32, u32, *mut u64, u32) -> i32;
#[cfg(feature = "solution-native-baseline")]
type NativeClosureTarget = unsafe extern "C" fn(*mut NativeRuntimeContext, i64) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeCellCreate = unsafe extern "C" fn(*mut NativeRuntimeContext, u32, u32, i64) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeCellLoad = unsafe extern "C" fn(*mut NativeRuntimeContext, i64, u32) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeCellStore = unsafe extern "C" fn(*mut NativeRuntimeContext, i64, u32, u32, i64) -> i32;

const MAX_NATIVE_ACTIVATION_DEPTH: usize = 512;
const MAX_NATIVE_STRING_BYTES: usize = 16 * 1024 * 1024;
const INLINE_NATIVE_ARGUMENTS: usize = 8;
const MAX_NATIVE_STRUCT_FIELD_NAME_BYTES: usize = 1024;
const NATIVE_LANGUAGE_THROW_STATUS: i32 = 3;
const NATIVE_CANCELLED_STATUS: i32 = 4;
const NATIVE_ACTIVATION_STATUS: i32 = 5;

#[repr(C)]
struct NativeRuntimeContext {
    status: i32,
    depth: usize,
    user_data: *mut c_void,
    frame: *mut VjNativeFrame,
    safepoint_roots: *mut NativeSafepointRoots,
    pending_result_type: Option<crate::types::TypeId>,
    resume_error: Option<RuntimeError>,
    defer_async_child: u32,
    defer_call_result: u32,
    pending_async_child: Option<crate::execution::TaskId>,
    pending_call_result: u32,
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

#[repr(C)]
#[derive(Clone, Copy)]
struct NativeStructField {
    name: *const u8,
    name_length: u32,
    value_tag: u32,
    value_auxiliary: u32,
    value_type_index: u32,
    value_payload: u64,
}

#[cfg(feature = "solution-native-baseline")]
#[repr(C)]
#[derive(Clone, Copy)]
struct NativeStructFieldRead {
    owner_output_index: u32,
    owner_module_index: u32,
    owner_item_index: u32,
    owner_type_index: u32,
    field_index: u32,
    field_type_index: u32,
}

#[cfg(feature = "solution-native-baseline")]
#[repr(C)]
#[derive(Clone, Copy)]
struct NativeEnumPayload {
    value_tag: u32,
    value_auxiliary: u32,
    value_type_index: u32,
    reserved: u32,
    value_payload: u64,
}

#[cfg(any(feature = "solution-native-baseline", feature = "solution-tiered-jit"))]
struct NativeHostAdapter<'a, 'program> {
    program: &'a TypedCfgProgram<'program>,
    host: &'a mut dyn HostFunctions,
    state: &'a mut ExecutionState<'program>,
    error: Option<RuntimeError>,
}

#[cfg(feature = "solution-native-baseline")]
#[derive(Clone)]
pub(crate) struct NativeTaskEntry {
    pub(crate) step: VjNativeStepFn,
    pub(crate) continuation_slot_count: usize,
    pub(crate) continuation_slot_tags: Arc<[u32]>,
    pub(crate) cancellation_resume_states: Arc<HashMap<u32, u32>>,
    pub(crate) allows_sync_call: bool,
}

#[cfg(feature = "solution-native-baseline")]
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub(crate) struct NativeArrayKinds {
    pub(crate) int: bool,
    pub(crate) string: bool,
    pub(crate) function: bool,
    pub(crate) structure: bool,
    pub(crate) generic: bool,
}

#[cfg(feature = "solution-native-baseline")]
pub(crate) struct NativeBaselineBackend;

#[cfg(feature = "solution-native-baseline")]
pub(crate) enum NativeStepOutcome {
    Returned {
        value: Option<RuntimeValue>,
        native_value: crate::native_abi::VjValue,
    },
    Activation(crate::execution::TaskId),
    CallActivation(crate::execution::TaskId),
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
            compiled_code: Vec::new(),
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
    compiled_code: Vec<NativeCompiledCode>,
    task_entries: HashMap<DeclarationId, NativeTaskEntry>,
}

#[cfg(feature = "solution-native-baseline")]
impl NativeBaselineSession<'_, '_> {
    #[cfg(test)]
    pub(crate) fn runtime_heap_gc_stats(&self) -> (usize, usize) {
        self.interpreter.runtime_heap_gc_stats()
    }

    #[cfg(test)]
    pub(crate) fn native_value_collection_due(&self) -> bool {
        self.interpreter.native_value_collection_due()
    }
}

#[cfg(feature = "solution-native-baseline")]
impl super::execution_backend::ExecutionSession for NativeBaselineSession<'_, '_> {
    fn run_application(
        &mut self,
        entry: DeclarationId,
        complete_async_entry: bool,
    ) -> Result<RuntimeValue, RuntimeError> {
        // Keep immutable type-support facts available across the whole entry
        // compilation. Each compiled function creates a nested scope, but the
        // program and its checked types remain unchanged until this call ends.
        let _struct_support_scope = NativeStructSupportScope::new();
        let function = find_entry(self.program, entry).ok_or_else(|| {
            backend_error(None, None, "entry declaration is missing from checked CFG")
        })?;
        NativeBaselineBackend::validate_entry(self.program, function, complete_async_entry)?;
        let program_liveness = analyze_cfg_function_liveness(self.program).map_err(|error| {
            backend_error(
                None,
                None,
                format!("native CFG liveness analysis failed: {error:?}"),
            )
        })?;
        let frame_layouts =
            crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(self.program)
                .map_err(|error| {
                    backend_error(
                        None,
                        None,
                        format!("native checked frame layout failed: {error:?}"),
                    )
                })?;
        let mut pending = vec![(entry, NativeAggregateInputs::default())];
        while let Some((declaration, aggregate_arguments)) = pending.pop() {
            if self.compiled_entries.contains_key(&declaration)
                || (declaration != entry && self.task_entries.contains_key(&declaration))
            {
                continue;
            }
            let target = find_declaration(self.program, declaration)
                .ok_or_else(|| backend_error(None, None, "native async call target is missing"))?;
            let compiled = NativeCompiledFunction::compile_with_aggregate_inputs(
                self.program,
                target,
                &aggregate_arguments,
                &frame_layouts,
                Some(&program_liveness),
                &self.compiled_code,
            )
            .map_err(|error| backend_error(Some(error.module), error.span, error.message))?;
            pending.extend(compiled.async_dependencies.iter().filter_map(|dependency| {
                (!self.task_entries.contains_key(dependency)).then(|| {
                    (
                        *dependency,
                        compiled
                            .async_dependency_aggregate_targets
                            .get(dependency)
                            .cloned()
                            .unwrap_or_default(),
                    )
                })
            }));
            self.task_entries.extend(
                compiled
                    .task_entries
                    .iter()
                    .map(|(key, value)| (*key, value.clone())),
            );
            self.compiled_code
                .extend(compiled.compiled_code.iter().cloned());
            self.compiled_entries.insert(declaration, compiled);
        }
        self.interpreter
            .set_native_task_entries(self.task_entries.clone());
        let types = self.program.types();
        let mut native_type_tags = vec![None; types.len()];
        let mut native_array_kinds = vec![None; types.len()];
        for (ty, kind) in types.indexed_types() {
            if let Some(tag) = native_value_tag(self.program, ty) {
                native_type_tags[ty.index() as usize] = Some(tag);
            }
            if !matches!(kind, TypeKind::Array(_)) {
                continue;
            }
            let array_kinds = NativeArrayKinds {
                int: is_native_int_array(self.program, ty),
                string: is_native_string_array(self.program, ty),
                function: is_native_function_array(self.program, ty),
                structure: is_native_struct_array(self.program, ty),
                generic: is_native_generic_array(self.program, ty),
            };
            if array_kinds.int
                || array_kinds.string
                || array_kinds.function
                || array_kinds.structure
                || array_kinds.generic
            {
                native_array_kinds[ty.index() as usize] = Some(array_kinds);
            }
        }
        self.interpreter.set_native_type_facts(
            types.arena_id(),
            native_type_tags,
            native_array_kinds,
        );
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
        materialize_result: bool,
    ) -> Result<NativeStepOutcome, RuntimeError> {
        #[cfg(feature = "execution-diagnostics")]
        let diagnostic_active_function = state.diagnostic_active_native_function();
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
            defer_async_child: 0,
            defer_call_result: 0,
            pending_async_child: None,
            pending_call_result: 0,
        };
        #[cfg(feature = "execution-diagnostics")]
        let native_invoke_started = std::time::Instant::now();
        let status = activation.invoke(
            entry,
            (&mut runtime_context as *mut NativeRuntimeContext).cast(),
            &[],
        );
        #[cfg(feature = "execution-diagnostics")]
        {
            adapter
                .state
                .record_native_code_invoke_time(native_invoke_started.elapsed().as_nanos());
        }
        let status =
            status.ok_or_else(|| backend_error(None, None, "native task activation is invalid"))?;
        if status == VjStatus::FAILED || runtime_context.status == VjStatus::FAILED.0 {
            return Err(adapter.error.take().unwrap_or_else(|| {
                native_failure_without_error(
                    runtime_context.status,
                    format!(
                        "native task step failed without a runtime error (status={status:?}, context_status={}, resume_state={}, pending_result_type={:?})",
                        runtime_context.status,
                        activation.resume_state,
                        runtime_context.pending_result_type
                    ),
                )
            }));
        }
        match status {
            VjStatus::OK => {
                let native_value = normalize_native_result_handle(state, activation.result);
                let value = materialize_result
                    .then(|| decode_native_result(program, state, native_value, result_type))
                    .transpose()?;
                Ok(NativeStepOutcome::Returned {
                    value,
                    native_value,
                })
            }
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
            VjStatus::ACTIVATION => {
                let child = runtime_context.pending_async_child.take().ok_or_else(|| {
                    backend_error(None, None, "native activation omitted its child task")
                })?;
                match runtime_context.pending_call_result {
                    0 => Ok(NativeStepOutcome::Activation(child)),
                    1 => {
                        runtime_context.pending_call_result = 0;
                        Ok(NativeStepOutcome::CallActivation(child))
                    }
                    _ => Err(backend_error(
                        None,
                        None,
                        "native activation returned an invalid call-result handoff",
                    )),
                }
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
        if program
            .modules
            .iter()
            .flat_map(|module| &module.functions)
            .any(|function| {
                function.declaration.is_some_and(|declaration| {
                    declaration.item_index
                        >= crate::native_abi::VJ_NATIVE_CLOSURE_REFERENCE_BIT as usize
                })
            })
        {
            return Err(backend_error(
                Some(function.module),
                None,
                "native function declaration index exceeds the disjoint callable identity range",
            ));
        }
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
            defer_async_child: 0,
            defer_call_result: 0,
            pending_async_child: None,
            pending_call_result: 0,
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
        if runtime_context.status != VjStatus::OK.0 {
            return Err(adapter.error.take().unwrap_or_else(|| {
                native_failure_without_error(
                    runtime_context.status,
                    "native entry failed without a runtime error".to_owned(),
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
                decode_native_task_result(program, state, result, ty)
            }
            Some(_) => result
                .as_integer()
                .map(RuntimeValue::Integer)
                .ok_or_else(|| {
                    backend_error(
                        Some(function.module),
                        None,
                        "native entry returned an invalid ABI v4 value",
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
    continuation_slot_tags: Arc<[u32]>,
    cancellation_resume_states: Arc<HashMap<u32, u32>>,
    #[cfg(feature = "solution-native-baseline")]
    task_entries: HashMap<DeclarationId, NativeTaskEntry>,
    #[cfg(feature = "solution-native-baseline")]
    async_dependencies: Vec<DeclarationId>,
    #[cfg(feature = "solution-native-baseline")]
    async_dependency_aggregate_targets: HashMap<DeclarationId, NativeAggregateInputs>,
    compiled_code: Vec<NativeCompiledCode>,
}

#[derive(Clone)]
struct NativeCompiledCode {
    declaration: DeclarationId,
    callable_targets: HashMap<CfgValueId, Vec<DeclarationId>>,
    inputs: NativeFunctionInputs,
    frame_parameter_indices: HashSet<usize>,
    frame_return: bool,
    direct_callee_frame_abis: HashMap<DeclarationId, NativeCallFrameAbi>,
    address: usize,
}

#[derive(Clone, Debug, Eq, PartialEq)]
struct NativeCallFrameAbi {
    parameter_indices: HashSet<usize>,
    returns_in_frame: bool,
}

fn native_direct_callee_frame_abis(
    function: &TypedCfgFunction,
    declaration: DeclarationId,
    callable_facts: &ProgramFunctionTargets,
    frame_parameters_by_declaration: &HashMap<DeclarationId, HashSet<usize>>,
    frame_return_declarations: &HashSet<DeclarationId>,
) -> HashMap<DeclarationId, NativeCallFrameAbi> {
    let Some(function_targets) = callable_facts.get(&declaration) else {
        return HashMap::new();
    };
    function
        .blocks
        .iter()
        .flat_map(|block| &block.instructions)
        .filter_map(|instruction| {
            let CfgInstructionKind::Call { callee, .. } = &instruction.kind else {
                return None;
            };
            function_targets.get(&callee.id)
        })
        .flatten()
        .copied()
        .map(|callee| {
            (
                callee,
                NativeCallFrameAbi {
                    parameter_indices: frame_parameters_by_declaration
                        .get(&callee)
                        .cloned()
                        .unwrap_or_default(),
                    returns_in_frame: frame_return_declarations.contains(&callee),
                },
            )
        })
        .collect()
}

fn reusable_native_code<'code>(
    function: &TypedCfgFunction,
    declaration: DeclarationId,
    callable_facts: &ProgramFunctionTargets,
    callable_inputs: &HashMap<DeclarationId, NativeFunctionInputs>,
    frame_parameters_by_declaration: &HashMap<DeclarationId, HashSet<usize>>,
    frame_return_declarations: &HashSet<DeclarationId>,
    compiled_code: &'code [NativeCompiledCode],
) -> Option<&'code NativeCompiledCode> {
    let targets = callable_facts
        .get(&declaration)
        .cloned()
        .unwrap_or_default();
    let inputs = callable_inputs
        .get(&declaration)
        .cloned()
        .unwrap_or_default();
    let frame_parameter_indices = frame_parameters_by_declaration
        .get(&declaration)
        .cloned()
        .unwrap_or_default();
    let frame_return = frame_return_declarations.contains(&declaration);
    let direct_callee_frame_abis = native_direct_callee_frame_abis(
        function,
        declaration,
        callable_facts,
        frame_parameters_by_declaration,
        frame_return_declarations,
    );
    compiled_code.iter().find(|compiled| {
        compiled.declaration == declaration
            && compiled.callable_targets == targets
            && compiled.inputs == inputs
            && compiled.frame_parameter_indices == frame_parameter_indices
            && compiled.frame_return == frame_return
            && compiled.direct_callee_frame_abis == direct_callee_frame_abis
    })
}

/// Runtime-owned native continuation state. `VjNativeFrame` is only a
/// call-scoped view over this storage; its pointers must never be parked in a
/// task record. Keeping the owned representation separate lets the scheduler
/// retain an activation across suspension without retaining caller arguments.
pub(crate) struct NativeActivation {
    resume_state: u32,
    cancellation_resume_states: Arc<HashMap<u32, u32>>,
    cancellation_unwinding: bool,
    slots: Vec<u64>,
    slot_tags: Arc<[u32]>,
    slot_initialized: Vec<u8>,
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
            cancellation_resume_states: Arc::new(HashMap::new()),
            cancellation_unwinding: false,
            slots: Vec::new(),
            slot_tags: Arc::from([]),
            slot_initialized: Vec::new(),
            initial_arguments: Vec::new(),
            awaited_task: VjValue::null(),
            resume_value: VjValue::null(),
            resume_error: None,
            result: VjValue::default(),
        }
    }
}

impl NativeActivation {
    #[cfg(all(
        feature = "solution-native-baseline",
        feature = "execution-diagnostics"
    ))]
    pub(crate) fn is_resumed(&self) -> bool {
        self.resume_state != 0
    }

    fn with_slot_count(slot_count: usize) -> Self {
        Self {
            slots: vec![0; slot_count],
            slot_tags: vec![crate::native_abi::VJ_VALUE_INVALID; slot_count].into(),
            slot_initialized: vec![0; slot_count],
            ..Self::default()
        }
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn for_native_task(
        slot_count: usize,
        arguments: Vec<VjValue>,
        cancellation_resume_states: Arc<HashMap<u32, u32>>,
        slot_tags: Arc<[u32]>,
    ) -> Self {
        debug_assert_eq!(slot_tags.len(), slot_count);
        Self {
            initial_arguments: arguments,
            cancellation_resume_states,
            slot_tags,
            ..Self::with_slot_count(slot_count)
        }
    }

    fn prepare_for_native_task(
        &mut self,
        slot_count: usize,
        argument_count: usize,
        cancellation_resume_states: Arc<HashMap<u32, u32>>,
        slot_tags: Arc<[u32]>,
    ) {
        debug_assert_eq!(slot_tags.len(), slot_count);
        self.resume_state = 0;
        self.cancellation_resume_states = cancellation_resume_states;
        self.cancellation_unwinding = false;
        self.slots.resize(slot_count, 0);
        self.slots.fill(0);
        self.slot_tags = slot_tags;
        self.slot_initialized.resize(slot_count, 0);
        self.slot_initialized.fill(0);
        self.initial_arguments.clear();
        self.initial_arguments.reserve(argument_count);
        self.awaited_task = VjValue::null();
        self.resume_value = VjValue::null();
        self.resume_error = None;
        self.result = VjValue::default();
    }

    fn retain_for_reuse(&mut self) -> usize {
        self.resume_state = 0;
        self.cancellation_unwinding = false;
        self.slots.fill(0);
        self.slot_initialized.fill(0);
        self.initial_arguments.clear();
        self.awaited_task = VjValue::null();
        self.resume_value = VjValue::null();
        self.resume_error = None;
        self.result = VjValue::default();
        self.slots.len()
    }

    pub(crate) fn set_initial_arguments_from_native(&mut self, arguments: &[VjValue]) {
        self.initial_arguments.clear();
        self.initial_arguments.reserve(arguments.len());
        self.initial_arguments
            .extend(arguments.iter().copied().map(|mut value| {
                if matches!(
                    value.tag,
                    crate::native_abi::VJ_VALUE_HEAP_HANDLE
                        | crate::native_abi::VJ_VALUE_TASK_HANDLE
                ) {
                    value.auxiliary = 0;
                }
                value
            }));
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn route_cancellation(&mut self) -> bool {
        if self.cancellation_unwinding {
            return true;
        }
        let Some(target) = self
            .cancellation_resume_states
            .get(&self.resume_state)
            .copied()
        else {
            return false;
        };
        self.resume_state = target;
        self.cancellation_unwinding = true;
        true
    }

    #[cfg(all(test, feature = "solution-native-baseline"))]
    pub(crate) fn set_test_continuation_slot(&mut self, index: usize, value: VjValue) {
        if self.slots.len() <= index {
            self.slots.resize(index + 1, 0);
            let mut tags = self.slot_tags.to_vec();
            tags.resize(index + 1, crate::native_abi::VJ_VALUE_INVALID);
            self.slot_tags = tags.into();
            self.slot_initialized.resize(index + 1, 0);
        }
        let mut tags = self.slot_tags.to_vec();
        tags[index] = value.tag;
        self.slot_tags = tags.into();
        self.slots[index] = value.payload;
        self.slot_initialized[index] = 1;
    }

    #[cfg(all(test, feature = "solution-native-baseline"))]
    pub(crate) fn resume_outcome(&self) -> Result<VjValue, RuntimeError> {
        self.resume_error.clone().map_or(Ok(self.resume_value), Err)
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn set_resume_outcome(&mut self, outcome: Result<RuntimeValue, RuntimeError>) {
        self.set_encoded_resume_outcome(outcome.and_then(encode_native_value));
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn set_encoded_resume_outcome(&mut self, outcome: Result<VjValue, RuntimeError>) {
        // The scheduler records the dependency in `RuntimeTask::waiting_on`
        // before parking this activation. Once that dependency settles, the
        // activation must not retain the old task handle: it is no longer an
        // activation root and a subsequent native step may publish a new one.
        self.awaited_task = VjValue::null();
        match outcome {
            Ok(value) => {
                self.resume_value = value;
                self.resume_error = None;
            }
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
        self.slots.len() == self.slot_tags.len()
            && self.slots.len() == self.slot_initialized.len()
            && self
                .slots
                .iter()
                .zip(self.slot_tags.iter())
                .zip(&self.slot_initialized)
                .filter(|(_, initialized)| **initialized != 0)
                .map(|((&payload, &tag), _)| VjValue { tag, auxiliary: 0, payload })
                .chain(self.initial_arguments.iter().copied())
                .chain([self.resume_value, self.result])
                .all(|value| match value.tag {
                    VJ_VALUE_TASK_HANDLE => true,
                    VJ_VALUE_FUNCTION_ID => value.auxiliary == 0,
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
    pub(crate) fn runtime_value_handles(
        &self,
        value_arena: u32,
    ) -> impl Iterator<Item = VjValue> + '_ {
        self.slots
            .iter()
            .zip(self.slot_tags.iter())
            .zip(&self.slot_initialized)
            .filter(|(_, initialized)| **initialized != 0)
            .map(|((&payload, &tag), _)| VjValue { tag, auxiliary: 0, payload })
            .chain(self.initial_arguments.iter().copied())
            .chain([self.resume_value, self.result])
            .filter_map(move |value| {
                if value.tag == VJ_VALUE_HEAP_HANDLE && !value.is_nullable_heap_handle_sentinel() {
                    Some(value)
                } else {
                    value.as_native_closure_handle(value_arena)
                }
            })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn runtime_task_handles(&self) -> impl Iterator<Item = VjValue> + '_ {
        self.slots
            .iter()
            .zip(self.slot_tags.iter())
            .zip(&self.slot_initialized)
            .filter(|(_, initialized)| **initialized != 0)
            .map(|((&payload, &tag), _)| VjValue { tag, auxiliary: 0, payload })
            .chain(self.initial_arguments.iter().copied())
            .chain([self.resume_value, self.result])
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
        if self.slots.len() != self.slot_tags.len()
            || self.slots.len() != self.slot_initialized.len()
        {
            return None;
        }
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
            slot_tags: if self.slot_tags.is_empty() {
                std::ptr::null_mut()
            } else {
                self.slot_tags.as_ptr()
            },
            initialized: if self.slot_initialized.is_empty() {
                std::ptr::null_mut()
            } else {
                self.slot_initialized.as_mut_ptr()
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
        debug_assert_eq!(self.slot_tags.len(), self.slots.len());
        debug_assert_eq!(self.slot_initialized.len(), self.slots.len());
        self.awaited_task = frame.awaited_task;
        self.resume_value = frame.resume_value;
        self.result = frame.result;
        if status != VjStatus::PENDING {
            self.resume_error = None;
        }
        Some(status)
    }
}

/// Reuses one cleared task frame for each checked continuation width. An
/// activation remains exclusively owned by its task while resumable; the pool
/// retains at most one frame for each layout observed by this execution.
#[cfg(feature = "solution-native-baseline")]
#[derive(Default)]
pub(crate) struct NativeActivationPool {
    free_by_slot_count: HashMap<usize, NativeActivation>,
}

#[cfg(feature = "solution-native-baseline")]
impl NativeActivationPool {
    pub(crate) fn take(
        &mut self,
        slot_count: usize,
        argument_count: usize,
        cancellation_resume_states: Arc<HashMap<u32, u32>>,
        slot_tags: Arc<[u32]>,
    ) -> NativeActivation {
        let mut activation = self
            .free_by_slot_count
            .remove(&slot_count)
            .unwrap_or_default();
        activation.prepare_for_native_task(
            slot_count,
            argument_count,
            cancellation_resume_states,
            slot_tags,
        );
        activation
    }

    pub(crate) fn recycle(&mut self, mut activation: NativeActivation) {
        let slot_count = activation.retain_for_reuse();
        if let std::collections::hash_map::Entry::Vacant(entry) =
            self.free_by_slot_count.entry(slot_count)
        {
            entry.insert(activation);
        }
    }
}

#[derive(Clone, Copy)]
struct NativeSpillSlot {
    index: usize,
    tag: u32,
}

#[derive(Clone)]
struct NativeInlineRecordSpill {
    fields: Box<[NativeSpillSlot]>,
}

#[derive(Default)]
pub(crate) struct NativeInlineScalarRecordSelection {
    pub(crate) values: HashSet<CfgValueId>,
    pub(crate) origins: HashMap<CfgValueId, CfgValueId>,
    pub(crate) locals: HashMap<LocalSlotId, CfgValueId>,
    pub(crate) parameter_roots: HashMap<LocalSlotId, CfgValueId>,
}

fn native_tagged_projection_parameter_supported(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    type_id: crate::types::TypeId,
    layouts: &crate::native_frame_layout::NativeFrameLayoutRegistry,
    function_targets: &HashMap<CfgValueId, Vec<DeclarationId>>,
) -> bool {
    layouts.is_flat_projection_frame_record(type_id)
        && layouts.record(type_id).is_some_and(|layout| {
            layout.fields.iter().all(|field| match field.shape {
                crate::native_frame_layout::NativeFrameValueShape::Scalar => matches!(
                    program.types().get(field.type_id),
                    Ok(TypeKind::Builtin(
                        BuiltinType::Int | BuiltinType::Float | BuiltinType::Bool
                    ))
                ),
                crate::native_frame_layout::NativeFrameValueShape::Reference => true,
                crate::native_frame_layout::NativeFrameValueShape::Tagged => {
                    is_native_optional_string(program, field.type_id)
                }
                crate::native_frame_layout::NativeFrameValueShape::Record(_) => false,
            })
        })
        && (function.asynchronous
            || function.blocks.iter().flat_map(|block| &block.instructions).all(|instruction| {
                let CfgInstructionKind::Call { callee, .. } = &instruction.kind else {
                    return true;
                };
                let Some(targets) = function_targets.get(&callee.id) else {
                    return false;
                };
                !targets.is_empty()
                    && targets.iter().all(|target| {
                        find_declaration(program, *target)
                            .is_some_and(|target| !target.asynchronous)
                    })
            }))
}

fn native_projection_frame_record_supported(
    program: &TypedCfgProgram<'_>,
    layout: &crate::native_frame_layout::NativeRecordFrameLayout,
) -> bool {
    layout.fields.iter().all(|field| match field.shape {
        crate::native_frame_layout::NativeFrameValueShape::Scalar => matches!(
            program.types().get(field.type_id),
            Ok(TypeKind::Builtin(
                BuiltinType::Int | BuiltinType::Float | BuiltinType::Bool
            ))
        ),
        crate::native_frame_layout::NativeFrameValueShape::Reference => true,
        crate::native_frame_layout::NativeFrameValueShape::Tagged => {
            is_native_optional_string(program, field.type_id)
        }
        crate::native_frame_layout::NativeFrameValueShape::Record(_) => false,
    })
}

fn native_shared_cell_slots(
    function: &TypedCfgFunction,
) -> Result<HashSet<usize>, NativeCompileError> {
    let fail = |message: &str| NativeCompileError::new(function.module, None, message.to_owned());
    let mut slots = HashSet::new();
    for capture in &function.captures {
        if capture.mode == crate::typed_hir::CaptureMode::SharedCell {
            let slot = function
                .slot_for_binding(capture.binding)
                .ok_or_else(|| fail("shared capture has no local slot"))?;
            slots.insert(slot.0);
        }
    }
    for instruction in function.blocks.iter().flat_map(|block| &block.instructions) {
        if let CfgInstructionKind::MakeClosure { captures, .. } = &instruction.kind {
            slots.extend(captures.iter().filter_map(|capture| {
                (capture.mode == crate::typed_hir::CaptureMode::SharedCell)
                    .then_some(capture.slot.0)
            }));
        }
    }
    if slots.iter().any(|slot| *slot >= function.local_count) {
        return Err(fail("shared-cell capture references an invalid local slot"));
    }
    Ok(slots)
}

fn native_enum_constructor_values(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
) -> HashMap<CfgValueId, (DeclarationId, usize)> {
    function
        .blocks
        .iter()
        .flat_map(|block| &block.instructions)
        .filter_map(|instruction| {
            let (
                Some(result),
                CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                    ModuleBinding::EnumVariant {
                        declaration,
                        variant_index,
                    },
                )),
            ) = (instruction.result, &instruction.kind)
            else {
                return None;
            };
            (program
                .enum_variant_payload_count(*declaration, *variant_index)
                .unwrap_or(0)
                > 0)
            .then_some((result.id, (*declaration, *variant_index)))
        })
        .collect()
}

fn is_native_continuation_spill_tag(tag: u32) -> bool {
    matches!(
        tag,
        VJ_VALUE_INT
            | VJ_VALUE_BOOL
            | VJ_VALUE_FLOAT64
            | VJ_VALUE_FUNCTION_ID
            | VJ_VALUE_HEAP_HANDLE
            | VJ_VALUE_TASK_HANDLE
    )
}

#[cfg(feature = "solution-native-baseline")]
fn native_continuation_spill_tag(
    program: &TypedCfgProgram<'_>,
    ty: crate::types::TypeId,
    _callable_targets: Option<&[DeclarationId]>,
) -> Option<u32> {
    if !is_function_type(program, ty) {
        return native_value_tag(program, ty).filter(|tag| is_native_continuation_spill_tag(*tag));
    }
    // Native callable registers use FUNCTION_ID for both named functions and
    // owner-managed closure references. Preserve that tag across suspension;
    // the closure marker lives in the payload and the GC root walker decodes it.
    Some(VJ_VALUE_FUNCTION_ID)
}

#[cfg(feature = "solution-native-baseline")]
fn local_callable_targets(
    function: &TypedCfgFunction,
    slot: LocalSlotId,
    callable_values: Option<&HashMap<CfgValueId, Vec<DeclarationId>>>,
) -> Option<Vec<DeclarationId>> {
    let callable_values = callable_values?;
    let mut targets = Vec::new();
    for instruction in function.blocks.iter().flat_map(|block| &block.instructions) {
        let value = match (&instruction.result, &instruction.kind) {
            (Some(result), CfgInstructionKind::LoadLocal(source)) if *source == slot => {
                Some(result.id)
            }
            (
                _,
                CfgInstructionKind::StoreLocal {
                    slot: destination,
                    value,
                },
            ) if *destination == slot => Some(value.id),
            _ => None,
        };
        if let Some(values) = value.and_then(|value| callable_values.get(&value)) {
            for target in values {
                if !targets.contains(target) {
                    targets.push(*target);
                }
            }
        }
    }
    (!targets.is_empty()).then_some(targets)
}

#[derive(Default)]
struct NativeContinuationLayout {
    slot_count: usize,
    slot_tags: Vec<u32>,
    locals: HashMap<LocalSlotId, NativeSpillSlot>,
    shared_cells: HashMap<LocalSlotId, NativeSpillSlot>,
    values: HashMap<CfgValueId, NativeSpillSlot>,
    inline_records: HashMap<CfgValueId, NativeInlineRecordSpill>,
    inline_locals: HashMap<LocalSlotId, NativeInlineRecordSpill>,
}

struct NativeFunctionFramePlan {
    inline_records: NativeInlineScalarRecordSelection,
    continuation: NativeContinuationLayout,
    call_continuations: Vec<CfgCallContinuationLiveness>,
    rematerialized_parameters: HashSet<LocalSlotId>,
}

fn reserve_inline_record_spill(
    module: ModuleId,
    program: &TypedCfgProgram<'_>,
    layouts: &crate::native_frame_layout::NativeFrameLayoutRegistry,
    record: &crate::native_frame_layout::NativeRecordFrameLayout,
    continuation: &mut NativeContinuationLayout,
) -> Result<NativeInlineRecordSpill, NativeCompileError> {
    let fail = |message: &str| NativeCompileError::new(module, None, message.to_owned());
    if record.word_kinds.is_empty()
        || record.word_kinds.iter().any(|kind| {
            !matches!(
                kind,
                crate::native_frame_layout::NativeFrameWordKind::Scalar
                    | crate::native_frame_layout::NativeFrameWordKind::Reference
            )
        })
    {
        return Err(fail("inline record has an unsupported frame word"));
    }
    let word_types = layouts
        .inline_word_types(record.type_id)
        .ok_or_else(|| fail("inline record has no flattened checked word types"))?;
    let mut fields = Vec::with_capacity(word_types.len());
    for (offset, type_id) in word_types.iter().copied().enumerate() {
        let tag = native_value_tag(program, type_id)
            .ok_or_else(|| fail("inline scalar record word has no native ABI tag"))?;
        let index = continuation
            .slot_count
            .checked_add(offset)
            .ok_or_else(|| fail("native continuation slot count overflow"))?;
        fields.push(NativeSpillSlot { index, tag });
        if index != continuation.slot_tags.len() {
            return Err(fail("inline record spill layout is not contiguous"));
        }
        continuation.slot_tags.push(tag);
    }
    if fields.len() != record.word_kinds.len() {
        return Err(fail(
            "inline scalar record word types differ from its frame layout",
        ));
    }
    continuation.slot_count = continuation
        .slot_count
        .checked_add(record.word_kinds.len())
        .ok_or_else(|| fail("native continuation slot count overflow"))?;
    Ok(NativeInlineRecordSpill {
        fields: fields.into_boxed_slice(),
    })
}

fn native_cancellation_resume_state(
    module: ModuleId,
    block_count: usize,
    suspension_block: CfgBlockId,
) -> Result<u32, NativeCompileError> {
    let state = block_count
        .checked_add(suspension_block.0)
        .and_then(|state| state.checked_add(1))
        .and_then(|state| u32::try_from(state).ok())
        .ok_or_else(|| {
            NativeCompileError::new(
                module,
                None,
                "native cancellation state identity overflow".to_owned(),
            )
        })?;
    Ok(state)
}

fn native_call_resume_state(
    module: ModuleId,
    block_count: usize,
    call_index: usize,
) -> Result<u32, NativeCompileError> {
    let state = block_count
        .checked_mul(2)
        .and_then(|state| state.checked_add(call_index))
        .and_then(|state| state.checked_add(1))
        .and_then(|state| u32::try_from(state).ok())
        .ok_or_else(|| {
            NativeCompileError::new(
                module,
                None,
                "native async-call continuation state identity overflow".to_owned(),
            )
        })?;
    Ok(state)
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
        let frame_layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(
            program,
        )
        .map_err(|error| {
            NativeCompileError::new(
                function.module,
                None,
                format!("native checked frame layout failed: {error:?}"),
            )
        })?;
        Self::compile_with_aggregate_inputs(
            program,
            function,
            &NativeAggregateInputs::default(),
            &frame_layouts,
            None,
            &[],
        )
    }

    fn compile_with_aggregate_inputs(
        program: &TypedCfgProgram<'_>,
        function: &TypedCfgFunction,
        root_aggregate_inputs: &NativeAggregateInputs,
        frame_layouts: &crate::native_frame_layout::NativeFrameLayoutRegistry,
        shared_program_liveness: Option<&[CfgFunctionLiveness]>,
        compiled_code: &[NativeCompiledCode],
    ) -> Result<Self, NativeCompileError> {
        #[cfg(feature = "solution-native-baseline")]
        let _struct_support_scope = NativeStructSupportScope::new();
        let mut functions = program
            .modules
            .iter()
            .flat_map(|module| module.functions.iter())
            .filter_map(|function| function.declaration.map(|id| (id, function)))
            .collect::<HashMap<_, _>>();
        for closure in program.modules.iter().flat_map(|module| &module.closures) {
            if let Some(code) = closure.closure_code
                && let Some(identity) = synthetic_closure_declaration(code)
            {
                functions.insert(identity, closure);
            }
        }
        let entry_declaration = native_function_identity(function).ok_or_else(|| {
            NativeCompileError::new(
                function.module,
                None,
                "native entry must have a named or synthetic declaration identity".to_owned(),
            )
        })?;
        let callable_analysis = resolve_program_function_targets(
            program,
            &functions,
            entry_declaration,
            root_aggregate_inputs,
        );
        let callable_facts = &callable_analysis.callable_targets;
        let reachable = reachable_functions(program, function, &functions, &callable_analysis)?;
        #[cfg(feature = "solution-native-baseline")]
        for reachable_function in &reachable {
            let function_targets = native_function_identity(reachable_function)
                .and_then(|identity| callable_facts.get(&identity));
            for instruction in reachable_function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
            {
                if let CfgInstructionKind::MakeStruct { fields, .. } = &instruction.kind
                    && fields.iter().any(|(_, _, value)| {
                        is_function_type(program, value.ty)
                            && !function_targets
                                .and_then(|targets| targets.get(&value.id))
                                .is_some_and(|targets| !targets.is_empty())
                    })
                {
                    return Err(NativeCompileError::new(
                        reachable_function.module,
                        Some(instruction.source),
                        "native baseline requires checked callable targets for function-valued nominal struct fields"
                            .to_owned(),
                    ));
                }
                if let (Some(result), CfgInstructionKind::CallableNarrow(value)) =
                    (instruction.result, &instruction.kind)
                {
                    let targets = function_targets.and_then(|values| values.get(&value.id));
                    if targets.is_none_or(|targets| {
                        targets.is_empty()
                            || targets.iter().any(|target| {
                                find_declaration(program, *target).is_none_or(|target| {
                                    !native_closure_signature_matches(program, result.ty, target)
                                })
                            })
                    }) {
                        return Err(NativeCompileError::new(
                            reachable_function.module,
                            Some(instruction.source),
                            "native callable narrowing requires proven targets with matching checked signatures"
                                .to_owned(),
                        ));
                    }
                }
            }
        }
        #[cfg(feature = "solution-native-baseline")]
        let native_activation_declarations =
            collect_native_activation_declarations(program, &reachable, callable_facts);
        #[cfg(feature = "solution-native-baseline")]
        let async_dependencies = collect_async_dependencies(
            program,
            &reachable,
            callable_facts,
            &native_activation_declarations,
        );
        #[cfg(feature = "solution-native-baseline")]
        let callable_inputs = Arc::new(
            callable_analysis
                .parameter_targets
                .keys()
                .map(|declaration| {
                    (
                        *declaration,
                        NativeFunctionInputs {
                            parameters: callable_analysis
                                .aggregate_parameters
                                .get(declaration)
                                .cloned()
                                .unwrap_or_default(),
                            captures: callable_analysis
                                .aggregate_captures
                                .get(declaration)
                                .cloned()
                                .unwrap_or_default(),
                            function_array_parameters: callable_analysis
                                .function_array_parameters
                                .get(declaration)
                                .cloned()
                                .unwrap_or_default(),
                            function_captures: callable_analysis
                                .function_captures
                                .get(declaration)
                                .cloned()
                                .unwrap_or_default(),
                            function_parameters: callable_analysis
                                .parameter_targets
                                .get(declaration)
                                .cloned()
                                .unwrap_or_default(),
                            callable_parameter_inputs_complete: callable_analysis
                                .callable_parameter_inputs_complete
                                .get(declaration)
                                .cloned()
                                .unwrap_or_default(),
                            callable_parameter_inputs_seen: callable_analysis
                                .callable_parameter_inputs_seen
                                .get(declaration)
                                .cloned()
                                .unwrap_or_default(),
                        },
                    )
                })
                .collect::<HashMap<_, _>>(),
        );
        #[cfg(feature = "solution-native-baseline")]
        let async_dependency_aggregate_targets = async_dependencies
            .iter()
            .map(|declaration| {
                (
                    *declaration,
                    NativeAggregateInputs {
                        functions: Arc::clone(&callable_inputs),
                    },
                )
            })
            .collect();
        let mut dynamic_call_targets = HashSet::new();
        for reachable_function in &reachable {
            let Some(declaration) = native_function_identity(reachable_function) else {
                continue;
            };
            let Some(function_targets) = callable_facts.get(&declaration) else {
                continue;
            };
            for instruction in reachable_function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
            {
                let CfgInstructionKind::Call { callee, .. } = &instruction.kind else {
                    continue;
                };
                if let Some(targets) = function_targets.get(&callee.id)
                    && targets.len() > 1
                {
                    dynamic_call_targets.extend(targets.iter().copied());
                }
            }
        }
        let native_frame_parameter_indices = native_frame_parameter_indices(
            program,
            &reachable,
            entry_declaration,
            &dynamic_call_targets,
            frame_layouts,
            callable_facts,
        );
        let native_frame_return_declarations = native_frame_return_declarations(
            program,
            &reachable,
            entry_declaration,
            &dynamic_call_targets,
            frame_layouts,
            callable_facts,
            &native_frame_parameter_indices,
        );
        #[cfg(feature = "solution-native-baseline")]
        let reusable_declarations = reachable
            .iter()
            .filter_map(|reachable_function| {
                let declaration = native_function_identity(reachable_function)?;
                if native_frame_parameter_indices.contains_key(&declaration) {
                    return None;
                }
                reusable_native_code(
                    reachable_function,
                    declaration,
                    callable_facts,
                    &callable_inputs,
                    &native_frame_parameter_indices,
                    &native_frame_return_declarations,
                    compiled_code,
                )
                .map(|_| declaration)
            })
            .collect::<HashSet<_>>();
        #[cfg(not(feature = "solution-native-baseline"))]
        let reusable_declarations = HashSet::new();
        #[cfg(feature = "solution-native-baseline")]
        let computed_program_liveness;
        #[cfg(feature = "solution-native-baseline")]
        let program_liveness = if let Some(liveness) = shared_program_liveness {
            liveness
        } else {
            computed_program_liveness =
                analyze_cfg_function_liveness(program).map_err(|error| {
                    NativeCompileError::new(
                        function.module,
                        None,
                        format!("native CFG liveness analysis failed: {error:?}"),
                    )
                })?;
            &computed_program_liveness
        };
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
        #[cfg(feature = "solution-native-baseline")]
        let mut terminator_safepoints_by_declaration =
            HashMap::<DeclarationId, Vec<CfgSafepointLiveness>>::new();
        let mut frame_plans_by_declaration =
            HashMap::<DeclarationId, NativeFunctionFramePlan>::new();
        for reachable_function in &reachable {
            let declaration = native_function_identity(reachable_function).ok_or_else(|| {
                NativeCompileError::new(
                    reachable_function.module,
                    None,
                    "native direct calls require a named function or noncapturing closure identity"
                        .to_owned(),
                )
            })?;
            let identity = cfg_function_identity(reachable_function).ok_or_else(|| {
                NativeCompileError::new(
                    reachable_function.module,
                    None,
                    "native function has no callable identity".to_owned(),
                )
            })?;
            let liveness = program_liveness
                .iter()
                .find(|function| function.function == identity)
                .cloned();
            let suspensions = liveness
                .as_ref()
                .map(|function| function.suspensions.clone())
                .unwrap_or_default();
            let empty_function_targets = HashMap::new();
            let function_targets = callable_facts
                .get(&declaration)
                .unwrap_or(&empty_function_targets);
            let mut call_continuations = liveness
                .as_ref()
                .map(|function| function.call_continuations.clone())
                .unwrap_or_default();
            call_continuations.retain(|continuation| {
                let Some(block) = reachable_function
                    .blocks
                    .iter()
                    .find(|block| block.id == continuation.block)
                else {
                    return false;
                };
                let Some(CfgInstruction {
                    kind: CfgInstructionKind::Call { callee, .. },
                    ..
                }) = block.instructions.get(continuation.instruction_index)
                else {
                    return false;
                };
                native_function_identity(reachable_function).is_some_and(|declaration| {
                    native_activation_declarations.contains(&declaration)
                }) && function_targets.get(&callee.id).is_some_and(|targets| {
                    targets
                        .iter()
                        .any(|target| native_activation_declarations.contains(target))
                })
            });
            let frame_call_argument_uses = native_frame_call_argument_uses(
                program,
                reachable_function,
                function_targets,
                &native_frame_parameter_indices,
            );
            let frame_return_values = if native_frame_return_declarations.contains(&declaration) {
                reachable_function
                    .blocks
                    .iter()
                    .filter_map(|block| match &block.terminator {
                        CfgTerminator::Return(Some(value)) => Some(value.id),
                        _ => None,
                    })
                    .collect::<HashSet<_>>()
            } else {
                HashSet::new()
            };
            // Freeze this selector once so continuation spills and Cranelift
            // lowering use the same checked ABI facts for every inline record.
            let inline_records = inline_scalar_record_values_with_abi(
                program,
                reachable_function,
                &frame_layouts,
                &suspensions,
                &frame_call_argument_uses,
                function_targets,
                &frame_return_values,
                &native_frame_return_declarations,
                &call_continuations,
            );
            let rematerialized_parameters = if reachable_function.asynchronous {
                inline_records
                    .parameter_roots
                    .iter()
                    .filter_map(|(slot, root)| {
                        let ty = reachable_function
                            .locals
                            .iter()
                            .find(|local| local.slot == *slot)
                            .map(|local| local.ty)?;
                        frame_layouts
                            .record(ty)
                            .is_some_and(|layout| {
                                layout.fields.iter().any(|field| {
                                    field.shape
                                        == crate::native_frame_layout::NativeFrameValueShape::Tagged
                                })
                            })
                            .then_some((*slot, *root))
                    })
                    .map(|(slot, _)| slot)
                    .collect::<HashSet<_>>()
            } else {
                HashSet::new()
            };
            #[cfg(feature = "solution-native-baseline")]
            safepoints_by_declaration.insert(
                declaration,
                liveness
                    .as_ref()
                    .map(|function| function.safepoints.clone())
                    .unwrap_or_default(),
            );
            #[cfg(feature = "solution-native-baseline")]
            terminator_safepoints_by_declaration.insert(
                declaration,
                liveness
                    .as_ref()
                    .map(|function| function.terminator_safepoints.clone())
                    .unwrap_or_default(),
            );
            let mut layout = NativeContinuationLayout::default();
            let shared_cell_slots = native_shared_cell_slots(reachable_function)?;
            if let Some(liveness) = &liveness {
                let enum_constructors = native_enum_constructor_values(program, reachable_function);
                let mut continuation_locals = liveness.local_slots.clone();
                let mut continuation_values = liveness.value_slots.clone();
                for continuation in &call_continuations {
                    for local in &continuation.live_slots {
                        if !continuation_locals
                            .iter()
                            .any(|candidate| candidate.slot == local.slot)
                        {
                            continuation_locals.push(*local);
                        }
                    }
                    for value in &continuation.live_values {
                        if !continuation_values
                            .iter()
                            .any(|candidate| candidate.value.id == value.id)
                        {
                            continuation_values
                                .push(crate::cfg_liveness::CfgValueSlot { value: *value });
                        }
                    }
                }
                continuation_locals.sort_by_key(|local| local.slot);
                continuation_values.sort_by_key(|value| value.value.id);
                for local in &continuation_locals {
                    if rematerialized_parameters.contains(&local.slot) {
                        continue;
                    }
                    if inline_records.locals.contains_key(&local.slot) {
                        if suspensions
                            .iter()
                            .any(|suspension| suspension.live_slots.contains(&local.slot))
                            || call_continuations.iter().any(|continuation| {
                                continuation
                                    .live_slots
                                    .iter()
                                    .any(|live| live.slot == local.slot)
                            })
                        {
                            let record = frame_layouts.record(local.ty).ok_or_else(|| {
                                NativeCompileError::new(
                                    reachable_function.module,
                                    None,
                                    "suspended inline record local has no checked frame layout"
                                        .to_owned(),
                                )
                            })?;
                            let spill = reserve_inline_record_spill(
                                reachable_function.module,
                                program,
                                &frame_layouts,
                                record,
                                &mut layout,
                            )?;
                            layout.inline_locals.insert(local.slot, spill);
                        }
                        continue;
                    }
                    let local_targets = local_callable_targets(
                        reachable_function,
                        local.slot,
                        Some(function_targets),
                    );
                    let Some(tag) =
                        native_continuation_spill_tag(program, local.ty, local_targets.as_deref())
                    else {
                        return Err(NativeCompileError::new(
                            reachable_function.module,
                            None,
                            format!(
                                "native continuation local has no supported spill representation: {:?}",
                                program.types().get(local.ty)
                            ),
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
                    layout.slot_tags.push(tag);
                    if shared_cell_slots.contains(&local.slot.0) {
                        layout.shared_cells.insert(
                            local.slot,
                            NativeSpillSlot {
                                index: layout.slot_count,
                                tag: VJ_VALUE_HEAP_HANDLE,
                            },
                        );
                        layout.slot_count += 1;
                        layout.slot_tags.push(VJ_VALUE_HEAP_HANDLE);
                    }
                }
                for value in &continuation_values {
                    if enum_constructors.contains_key(&value.value.id) {
                        continue;
                    }
                    if inline_records.values.contains(&value.value.id) {
                        let is_suspended = suspensions.iter().any(|suspension| {
                            suspension
                                .live_values
                                .iter()
                                .any(|live| live.id == value.value.id)
                        }) || call_continuations.iter().any(|continuation| {
                            continuation
                                .live_values
                                .iter()
                                .any(|live| live.id == value.value.id)
                        });
                        if is_suspended {
                            let record = frame_layouts.record(value.value.ty).ok_or_else(|| {
                                NativeCompileError::new(
                                    reachable_function.module,
                                    None,
                                    "suspended inline record has no checked frame layout"
                                        .to_owned(),
                                )
                            })?;
                            let spill = reserve_inline_record_spill(
                                reachable_function.module,
                                program,
                                &frame_layouts,
                                record,
                                &mut layout,
                            )?;
                            layout.inline_records.insert(value.value.id, spill);
                        }
                        continue;
                    }
                    let Some(tag) = native_continuation_spill_tag(
                        program,
                        value.value.ty,
                        function_targets.get(&value.value.id).map(Vec::as_slice),
                    ) else {
                        let producer = reachable_function
                            .blocks
                            .iter()
                            .flat_map(|block| &block.instructions)
                            .find(|instruction| {
                                instruction
                                    .result
                                    .is_some_and(|result| result.id == value.value.id)
                            });
                        let source_expression = producer
                            .and_then(|instruction| {
                                program.source_text(reachable_function.module, instruction.source)
                            })
                            .unwrap_or("<unknown>");
                        return Err(NativeCompileError::new(
                            reachable_function.module,
                            None,
                            format!(
                                "native continuation CFG value {:?} in {:?} from `{source_expression}` has no supported spill representation (callable targets: {:?}): {:?}",
                                value.value.id,
                                declaration,
                                function_targets.get(&value.value.id),
                                program.types().get(value.value.ty),
                            ),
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
                    layout.slot_tags.push(tag);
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
            if layout.slot_tags.len() != layout.slot_count {
                return Err(NativeCompileError::new(
                    reachable_function.module,
                    None,
                    "native continuation payload and checked tag layouts differ".to_owned(),
                ));
            }
            suspensions_by_declaration.insert(declaration, suspensions);
            frame_plans_by_declaration.insert(
                declaration,
                NativeFunctionFramePlan {
                    inline_records,
                    continuation: layout,
                    call_continuations,
                    rematerialized_parameters,
                },
            );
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
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol("vj_native_string_concat", native_string_concat as *const u8);
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol(
            "vj_native_integer_division",
            native_integer_division as *const u8,
        );
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol(
            "vj_native_optional_int_unwrap",
            native_optional_int_unwrap as *const u8,
        );
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol(
            "vj_native_optional_int_wrap",
            native_optional_int_wrap as *const u8,
        );
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol(
            "vj_native_string_compare",
            native_string_compare as *const u8,
        );
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol(
            "vj_native_int_array_literal",
            native_int_array_literal as *const u8,
        );
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol(
            "vj_native_int_array_index",
            native_int_array_index as *const u8,
        );
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol(
            "vj_native_string_array_literal",
            native_string_array_literal as *const u8,
        );
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol(
            "vj_native_string_array_index",
            native_string_array_index as *const u8,
        );
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol("vj_native_array_length", native_array_length as *const u8);
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol(
            "vj_native_value_array_literal",
            native_value_array_literal as *const u8,
        );
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol(
            "vj_native_value_array_index",
            native_value_array_index as *const u8,
        );
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol(
            "vj_native_struct_literal",
            native_struct_literal as *const u8,
        );
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol("vj_native_struct_field", native_struct_field as *const u8);
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol("vj_native_struct_fields", native_struct_fields as *const u8);
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol("vj_native_struct_set", native_struct_set as *const u8);
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol(
            "vj_native_enum_construct",
            native_enum_construct as *const u8,
        );
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol("vj_native_enum_tag", native_enum_tag as *const u8);
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol("vj_native_enum_payload", native_enum_payload as *const u8);
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol(
            "vj_native_struct_array_literal",
            native_struct_array_literal as *const u8,
        );
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol(
            "vj_native_struct_array_index",
            native_struct_array_index as *const u8,
        );
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol("vj_native_array_append", native_array_append as *const u8);
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol("vj_native_array_set", native_array_set as *const u8);
        jit_builder.symbol(
            "vj_native_closure_create",
            native_closure_create as *const u8,
        );
        jit_builder.symbol(
            "vj_native_closure_captures",
            native_closure_captures as *const u8,
        );
        jit_builder.symbol(
            "vj_native_closure_target",
            native_closure_target as *const u8,
        );
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol("vj_native_cell_create", native_cell_create as *const u8);
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol("vj_native_cell_load", native_cell_load as *const u8);
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol("vj_native_cell_store", native_cell_store as *const u8);
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol("vj_native_global_load", native_global_load as *const u8);
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol("vj_native_global_store", native_global_store as *const u8);
        jit_builder.symbol("vj_native_frame_enter", native_frame_enter as *const u8);
        jit_builder.symbol("vj_native_frame_leave", native_frame_leave as *const u8);
        jit_builder.symbol("vj_native_suspend", native_suspend as *const u8);
        jit_builder.symbol("vj_native_resume_value", native_resume_value as *const u8);
        jit_builder.symbol("vj_native_create_task", native_create_task as *const u8);
        #[cfg(feature = "solution-native-baseline")]
        for (index, reachable_function) in reachable.iter().enumerate() {
            let Some(declaration) = native_function_identity(reachable_function) else {
                continue;
            };
            if let Some(reused) = reusable_native_code(
                reachable_function,
                declaration,
                callable_facts,
                &callable_inputs,
                &native_frame_parameter_indices,
                &native_frame_return_declarations,
                compiled_code,
            ) {
                jit_builder.symbol(
                    format!("vj_native_function_{index}"),
                    reused.address as *const u8,
                );
            }
        }
        let mut module = JITModule::new(jit_builder);
        #[cfg(all(
            feature = "solution-native-baseline",
            feature = "execution-diagnostics"
        ))]
        let mut diagnostic_jit_functions = Vec::new();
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
        let mut string_concat_signature = module.make_signature();
        string_concat_signature
            .params
            .push(AbiParam::new(pointer_type));
        string_concat_signature
            .params
            .push(AbiParam::new(types::I64));
        string_concat_signature
            .params
            .push(AbiParam::new(types::I64));
        string_concat_signature
            .returns
            .push(AbiParam::new(types::I64));
        let string_concat_id = module
            .declare_function(
                "vj_native_string_concat",
                Linkage::Import,
                &string_concat_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut integer_division_signature = module.make_signature();
        integer_division_signature
            .params
            .push(AbiParam::new(pointer_type));
        integer_division_signature
            .params
            .push(AbiParam::new(types::I64));
        integer_division_signature
            .params
            .push(AbiParam::new(types::I64));
        integer_division_signature
            .params
            .push(AbiParam::new(types::I32));
        integer_division_signature
            .returns
            .push(AbiParam::new(types::I64));
        let integer_division_id = module
            .declare_function(
                "vj_native_integer_division",
                Linkage::Import,
                &integer_division_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut optional_int_unwrap_signature = module.make_signature();
        optional_int_unwrap_signature
            .returns
            .push(AbiParam::new(types::I64));
        optional_int_unwrap_signature
            .params
            .push(AbiParam::new(pointer_type));
        optional_int_unwrap_signature
            .params
            .push(AbiParam::new(types::I64));
        let optional_int_unwrap_id = module
            .declare_function(
                "vj_native_optional_int_unwrap",
                Linkage::Import,
                &optional_int_unwrap_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut optional_int_wrap_signature = module.make_signature();
        optional_int_wrap_signature
            .returns
            .push(AbiParam::new(types::I64));
        optional_int_wrap_signature
            .params
            .push(AbiParam::new(pointer_type));
        optional_int_wrap_signature
            .params
            .push(AbiParam::new(types::I64));
        let optional_int_wrap_id = module
            .declare_function(
                "vj_native_optional_int_wrap",
                Linkage::Import,
                &optional_int_wrap_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut string_compare_signature = module.make_signature();
        string_compare_signature
            .params
            .push(AbiParam::new(pointer_type));
        string_compare_signature
            .params
            .push(AbiParam::new(types::I64));
        string_compare_signature
            .params
            .push(AbiParam::new(types::I64));
        string_compare_signature
            .returns
            .push(AbiParam::new(types::I64));
        let string_compare_id = module
            .declare_function(
                "vj_native_string_compare",
                Linkage::Import,
                &string_compare_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut int_array_literal_signature = module.make_signature();
        int_array_literal_signature
            .params
            .push(AbiParam::new(pointer_type));
        int_array_literal_signature
            .params
            .push(AbiParam::new(pointer_type));
        int_array_literal_signature
            .params
            .push(AbiParam::new(types::I64));
        int_array_literal_signature
            .returns
            .push(AbiParam::new(types::I64));
        let int_array_literal_id = module
            .declare_function(
                "vj_native_int_array_literal",
                Linkage::Import,
                &int_array_literal_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut int_array_index_signature = module.make_signature();
        int_array_index_signature
            .params
            .push(AbiParam::new(pointer_type));
        int_array_index_signature
            .params
            .push(AbiParam::new(types::I64));
        int_array_index_signature
            .params
            .push(AbiParam::new(types::I64));
        int_array_index_signature
            .returns
            .push(AbiParam::new(types::I64));
        let int_array_index_id = module
            .declare_function(
                "vj_native_int_array_index",
                Linkage::Import,
                &int_array_index_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut string_array_literal_signature = module.make_signature();
        string_array_literal_signature
            .params
            .push(AbiParam::new(pointer_type));
        string_array_literal_signature
            .params
            .push(AbiParam::new(types::I32));
        string_array_literal_signature
            .params
            .push(AbiParam::new(pointer_type));
        string_array_literal_signature
            .params
            .push(AbiParam::new(types::I64));
        string_array_literal_signature
            .returns
            .push(AbiParam::new(types::I64));
        let string_array_literal_id = module
            .declare_function(
                "vj_native_string_array_literal",
                Linkage::Import,
                &string_array_literal_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut string_array_index_signature = module.make_signature();
        string_array_index_signature
            .params
            .push(AbiParam::new(pointer_type));
        string_array_index_signature
            .params
            .push(AbiParam::new(types::I64));
        string_array_index_signature
            .params
            .push(AbiParam::new(types::I64));
        string_array_index_signature
            .params
            .push(AbiParam::new(types::I32));
        string_array_index_signature
            .returns
            .push(AbiParam::new(types::I64));
        let string_array_index_id = module
            .declare_function(
                "vj_native_string_array_index",
                Linkage::Import,
                &string_array_index_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut array_length_signature = module.make_signature();
        array_length_signature
            .params
            .push(AbiParam::new(pointer_type));
        array_length_signature
            .params
            .push(AbiParam::new(types::I64));
        array_length_signature
            .params
            .push(AbiParam::new(types::I32));
        array_length_signature
            .returns
            .push(AbiParam::new(types::I64));
        let array_length_id = module
            .declare_function(
                "vj_native_array_length",
                Linkage::Import,
                &array_length_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut value_array_literal_signature = module.make_signature();
        value_array_literal_signature
            .params
            .push(AbiParam::new(pointer_type));
        value_array_literal_signature
            .params
            .push(AbiParam::new(types::I32));
        value_array_literal_signature
            .params
            .push(AbiParam::new(pointer_type));
        value_array_literal_signature
            .params
            .push(AbiParam::new(types::I64));
        value_array_literal_signature
            .returns
            .push(AbiParam::new(types::I64));
        let value_array_literal_id = module
            .declare_function(
                "vj_native_value_array_literal",
                Linkage::Import,
                &value_array_literal_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut value_array_index_signature = module.make_signature();
        value_array_index_signature
            .params
            .push(AbiParam::new(pointer_type));
        value_array_index_signature
            .params
            .push(AbiParam::new(types::I64));
        value_array_index_signature
            .params
            .push(AbiParam::new(types::I64));
        value_array_index_signature
            .params
            .push(AbiParam::new(types::I32));
        value_array_index_signature
            .returns
            .push(AbiParam::new(types::I64));
        let value_array_index_id = module
            .declare_function(
                "vj_native_value_array_index",
                Linkage::Import,
                &value_array_index_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut struct_literal_signature = module.make_signature();
        struct_literal_signature
            .params
            .push(AbiParam::new(pointer_type));
        struct_literal_signature
            .params
            .push(AbiParam::new(types::I32));
        struct_literal_signature
            .params
            .push(AbiParam::new(types::I32));
        struct_literal_signature
            .params
            .push(AbiParam::new(types::I32));
        struct_literal_signature
            .params
            .push(AbiParam::new(pointer_type));
        struct_literal_signature
            .params
            .push(AbiParam::new(types::I64));
        struct_literal_signature
            .returns
            .push(AbiParam::new(types::I64));
        let struct_literal_id = module
            .declare_function(
                "vj_native_struct_literal",
                Linkage::Import,
                &struct_literal_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut struct_field_signature = module.make_signature();
        struct_field_signature
            .params
            .push(AbiParam::new(pointer_type));
        struct_field_signature
            .params
            .push(AbiParam::new(types::I64));
        struct_field_signature
            .params
            .push(AbiParam::new(types::I32));
        struct_field_signature
            .params
            .push(AbiParam::new(types::I32));
        struct_field_signature
            .params
            .push(AbiParam::new(types::I32));
        struct_field_signature
            .params
            .push(AbiParam::new(types::I32));
        struct_field_signature
            .params
            .push(AbiParam::new(types::I32));
        struct_field_signature
            .returns
            .push(AbiParam::new(types::I64));
        let struct_field_id = module
            .declare_function(
                "vj_native_struct_field",
                Linkage::Import,
                &struct_field_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut struct_fields_signature = module.make_signature();
        struct_fields_signature
            .params
            .push(AbiParam::new(pointer_type));
        struct_fields_signature
            .params
            .push(AbiParam::new(types::I64));
        struct_fields_signature
            .params
            .push(AbiParam::new(pointer_type));
        struct_fields_signature
            .params
            .push(AbiParam::new(types::I64));
        struct_fields_signature
            .params
            .push(AbiParam::new(pointer_type));
        struct_fields_signature
            .returns
            .push(AbiParam::new(types::I32));
        let struct_fields_id = module
            .declare_function(
                "vj_native_struct_fields",
                Linkage::Import,
                &struct_fields_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut struct_set_signature = module.make_signature();
        struct_set_signature
            .params
            .push(AbiParam::new(pointer_type));
        struct_set_signature.params.push(AbiParam::new(types::I64));
        for _ in 0..4 {
            struct_set_signature.params.push(AbiParam::new(types::I32));
        }
        struct_set_signature.params.push(AbiParam::new(types::I32));
        struct_set_signature.params.push(AbiParam::new(types::I32));
        struct_set_signature.params.push(AbiParam::new(types::I64));
        struct_set_signature.returns.push(AbiParam::new(types::I64));
        let struct_set_id = module
            .declare_function(
                "vj_native_struct_set",
                Linkage::Import,
                &struct_set_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut enum_construct_signature = module.make_signature();
        enum_construct_signature
            .params
            .push(AbiParam::new(pointer_type));
        for _ in 0..4 {
            enum_construct_signature
                .params
                .push(AbiParam::new(types::I32));
        }
        enum_construct_signature
            .params
            .push(AbiParam::new(pointer_type));
        enum_construct_signature
            .params
            .push(AbiParam::new(types::I64));
        enum_construct_signature
            .returns
            .push(AbiParam::new(types::I64));
        let enum_construct_id = module
            .declare_function(
                "vj_native_enum_construct",
                Linkage::Import,
                &enum_construct_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut enum_tag_signature = module.make_signature();
        enum_tag_signature.params.push(AbiParam::new(pointer_type));
        enum_tag_signature.params.push(AbiParam::new(types::I64));
        for _ in 0..3 {
            enum_tag_signature.params.push(AbiParam::new(types::I32));
        }
        enum_tag_signature.returns.push(AbiParam::new(types::I64));
        let enum_tag_id = module
            .declare_function("vj_native_enum_tag", Linkage::Import, &enum_tag_signature)
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut enum_payload_signature = module.make_signature();
        enum_payload_signature
            .params
            .push(AbiParam::new(pointer_type));
        enum_payload_signature
            .params
            .push(AbiParam::new(types::I64));
        for _ in 0..5 {
            enum_payload_signature
                .params
                .push(AbiParam::new(types::I32));
        }
        enum_payload_signature
            .returns
            .push(AbiParam::new(types::I64));
        let enum_payload_id = module
            .declare_function(
                "vj_native_enum_payload",
                Linkage::Import,
                &enum_payload_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut struct_array_literal_signature = module.make_signature();
        struct_array_literal_signature
            .params
            .push(AbiParam::new(pointer_type));
        struct_array_literal_signature
            .params
            .push(AbiParam::new(types::I32));
        struct_array_literal_signature
            .params
            .push(AbiParam::new(types::I32));
        struct_array_literal_signature
            .params
            .push(AbiParam::new(types::I32));
        struct_array_literal_signature
            .params
            .push(AbiParam::new(pointer_type));
        struct_array_literal_signature
            .params
            .push(AbiParam::new(types::I64));
        struct_array_literal_signature
            .returns
            .push(AbiParam::new(types::I64));
        let struct_array_literal_id = module
            .declare_function(
                "vj_native_struct_array_literal",
                Linkage::Import,
                &struct_array_literal_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut struct_array_index_signature = module.make_signature();
        struct_array_index_signature
            .params
            .push(AbiParam::new(pointer_type));
        struct_array_index_signature
            .params
            .push(AbiParam::new(types::I64));
        struct_array_index_signature
            .params
            .push(AbiParam::new(types::I64));
        struct_array_index_signature
            .params
            .push(AbiParam::new(types::I32));
        struct_array_index_signature
            .returns
            .push(AbiParam::new(types::I64));
        let struct_array_index_id = module
            .declare_function(
                "vj_native_struct_array_index",
                Linkage::Import,
                &struct_array_index_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut array_append_signature = module.make_signature();
        array_append_signature
            .params
            .push(AbiParam::new(pointer_type));
        array_append_signature
            .params
            .push(AbiParam::new(types::I64));
        array_append_signature
            .params
            .push(AbiParam::new(types::I32));
        array_append_signature
            .params
            .push(AbiParam::new(types::I32));
        array_append_signature
            .params
            .push(AbiParam::new(types::I64));
        array_append_signature
            .returns
            .push(AbiParam::new(types::I64));
        let array_append_id = module
            .declare_function(
                "vj_native_array_append",
                Linkage::Import,
                &array_append_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut array_set_signature = module.make_signature();
        array_set_signature.params.push(AbiParam::new(pointer_type));
        array_set_signature.params.push(AbiParam::new(types::I64));
        array_set_signature.params.push(AbiParam::new(types::I64));
        array_set_signature.params.push(AbiParam::new(types::I32));
        array_set_signature.params.push(AbiParam::new(types::I32));
        array_set_signature.params.push(AbiParam::new(types::I64));
        array_set_signature.returns.push(AbiParam::new(types::I64));
        let array_set_id = module
            .declare_function("vj_native_array_set", Linkage::Import, &array_set_signature)
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut closure_create_signature = module.make_signature();
        closure_create_signature
            .params
            .push(AbiParam::new(pointer_type));
        closure_create_signature
            .params
            .push(AbiParam::new(types::I32));
        closure_create_signature
            .params
            .push(AbiParam::new(types::I32));
        closure_create_signature
            .params
            .push(AbiParam::new(types::I32));
        closure_create_signature
            .params
            .push(AbiParam::new(pointer_type));
        closure_create_signature
            .params
            .push(AbiParam::new(types::I64));
        closure_create_signature
            .params
            .push(AbiParam::new(types::I32));
        closure_create_signature
            .returns
            .push(AbiParam::new(types::I64));
        let closure_create_id = module
            .declare_function(
                "vj_native_closure_create",
                Linkage::Import,
                &closure_create_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut closure_captures_signature = module.make_signature();
        closure_captures_signature
            .params
            .push(AbiParam::new(pointer_type));
        closure_captures_signature
            .params
            .push(AbiParam::new(types::I64));
        for _ in 0..3 {
            closure_captures_signature
                .params
                .push(AbiParam::new(types::I32));
        }
        closure_captures_signature
            .params
            .push(AbiParam::new(pointer_type));
        closure_captures_signature
            .params
            .push(AbiParam::new(types::I32));
        closure_captures_signature
            .returns
            .push(AbiParam::new(types::I32));
        let closure_captures_id = module
            .declare_function(
                "vj_native_closure_captures",
                Linkage::Import,
                &closure_captures_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut closure_target_signature = module.make_signature();
        closure_target_signature
            .params
            .push(AbiParam::new(pointer_type));
        closure_target_signature
            .params
            .push(AbiParam::new(types::I64));
        closure_target_signature
            .returns
            .push(AbiParam::new(types::I64));
        let closure_target_id = module
            .declare_function(
                "vj_native_closure_target",
                Linkage::Import,
                &closure_target_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut cell_create_signature = module.make_signature();
        cell_create_signature
            .params
            .push(AbiParam::new(pointer_type));
        cell_create_signature.params.push(AbiParam::new(types::I32));
        cell_create_signature.params.push(AbiParam::new(types::I32));
        cell_create_signature.params.push(AbiParam::new(types::I64));
        cell_create_signature
            .returns
            .push(AbiParam::new(types::I64));
        let cell_create_id = module
            .declare_function(
                "vj_native_cell_create",
                Linkage::Import,
                &cell_create_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut cell_load_signature = module.make_signature();
        cell_load_signature.params.push(AbiParam::new(pointer_type));
        cell_load_signature.params.push(AbiParam::new(types::I64));
        cell_load_signature.params.push(AbiParam::new(types::I32));
        cell_load_signature.returns.push(AbiParam::new(types::I64));
        let cell_load_id = module
            .declare_function("vj_native_cell_load", Linkage::Import, &cell_load_signature)
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut cell_store_signature = module.make_signature();
        cell_store_signature
            .params
            .push(AbiParam::new(pointer_type));
        cell_store_signature.params.push(AbiParam::new(types::I64));
        cell_store_signature.params.push(AbiParam::new(types::I32));
        cell_store_signature.params.push(AbiParam::new(types::I32));
        cell_store_signature.params.push(AbiParam::new(types::I64));
        cell_store_signature.returns.push(AbiParam::new(types::I32));
        let cell_store_id = module
            .declare_function(
                "vj_native_cell_store",
                Linkage::Import,
                &cell_store_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut global_load_signature = module.make_signature();
        global_load_signature
            .params
            .push(AbiParam::new(pointer_type));
        for _ in 0..3 {
            global_load_signature.params.push(AbiParam::new(types::I32));
        }
        global_load_signature
            .returns
            .push(AbiParam::new(types::I64));
        let global_load_id = module
            .declare_function(
                "vj_native_global_load",
                Linkage::Import,
                &global_load_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut global_store_signature = module.make_signature();
        global_store_signature
            .params
            .push(AbiParam::new(pointer_type));
        for _ in 0..4 {
            global_store_signature
                .params
                .push(AbiParam::new(types::I32));
        }
        global_store_signature
            .params
            .push(AbiParam::new(types::I64));
        global_store_signature
            .returns
            .push(AbiParam::new(types::I32));
        let global_store_id = module
            .declare_function(
                "vj_native_global_store",
                Linkage::Import,
                &global_store_signature,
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
                cfg_function_identity(reachable_function) == cfg_function_identity(function),
                native_function_identity(reachable_function)
                    .and_then(|identity| callable_analysis.parameter_targets.get(&identity))
                    .map(Vec::as_slice)
                    .unwrap_or(&[]),
                native_function_identity(reachable_function)
                    .and_then(|identity| {
                        callable_analysis
                            .callable_parameter_inputs_complete
                            .get(&identity)
                    })
                    .map(Vec::as_slice)
                    .unwrap_or(&[]),
                native_function_identity(reachable_function)
                    .and_then(|identity| callable_analysis.return_targets.get(&identity))
                    .map(Vec::as_slice)
                    .unwrap_or(&[]),
            )?;
            let declaration = native_function_identity(reachable_function).ok_or_else(|| {
                NativeCompileError::new(
                    reachable_function.module,
                    None,
                    "native direct calls require a named function or noncapturing closure identity"
                        .to_owned(),
                )
            })?;
            let mut signature = module.make_signature();
            signature
                .params
                .push(AbiParam::new(module.isa().pointer_type()));
            if native_frame_return_declarations.contains(&declaration) {
                signature
                    .params
                    .push(AbiParam::new(module.isa().pointer_type()));
            }
            for (parameter_index, _) in reachable_function.parameters.iter().enumerate() {
                signature.params.push(AbiParam::new(
                    if native_frame_parameter_indices
                        .get(&declaration)
                        .is_some_and(|indices| indices.contains(&parameter_index))
                    {
                        module.isa().pointer_type()
                    } else {
                        types::I64
                    },
                ));
            }
            let parameter_count = signature.params.len() + reachable_function.captures.len();
            signature
                .params
                .resize(parameter_count, AbiParam::new(types::I64));
            signature.returns.push(AbiParam::new(types::I64));
            let linkage = if reusable_declarations.contains(&declaration) {
                Linkage::Import
            } else {
                Linkage::Local
            };
            let name = format!("vj_native_function_{index}");
            let function_id = module
                .declare_function(&name, linkage, &signature)
                .map_err(|error| {
                    NativeCompileError::new(reachable_function.module, None, error.to_string())
                })?;
            function_ids.insert(declaration, function_id);
        }

        for reachable_function in &reachable {
            let declaration = native_function_identity(reachable_function)
                .expect("reachable native callable has a synthetic or named identity");
            if reusable_declarations.contains(&declaration) {
                continue;
            }
            let suspensions = suspensions_by_declaration
                .get(&declaration)
                .map(Vec::as_slice)
                .unwrap_or(&[]);
            let call_continuations = frame_plans_by_declaration[&declaration]
                .call_continuations
                .as_slice();
            #[cfg(feature = "solution-native-baseline")]
            let safepoints = safepoints_by_declaration
                .get(&declaration)
                .map(Vec::as_slice)
                .unwrap_or(&[]);
            #[cfg(feature = "solution-native-baseline")]
            let terminator_safepoints = terminator_safepoints_by_declaration
                .get(&declaration)
                .map(Vec::as_slice)
                .unwrap_or(&[]);
            #[cfg(not(feature = "solution-native-baseline"))]
            let safepoints: &[CfgSafepointLiveness] = &[];
            #[cfg(not(feature = "solution-native-baseline"))]
            let terminator_safepoints: &[CfgSafepointLiveness] = &[];
            let function_id = function_ids[&declaration];
            let mut context = module.make_context();
            context.func.signature = module.make_signature();
            context
                .func
                .signature
                .params
                .push(AbiParam::new(module.isa().pointer_type()));
            if native_frame_return_declarations.contains(&declaration) {
                context
                    .func
                    .signature
                    .params
                    .push(AbiParam::new(module.isa().pointer_type()));
            }
            for (parameter_index, _) in reachable_function.parameters.iter().enumerate() {
                context.func.signature.params.push(AbiParam::new(
                    if native_frame_parameter_indices
                        .get(&declaration)
                        .is_some_and(|indices| indices.contains(&parameter_index))
                    {
                        module.isa().pointer_type()
                    } else {
                        types::I64
                    },
                ));
            }
            let parameter_count =
                context.func.signature.params.len() + reachable_function.captures.len();
            context
                .func
                .signature
                .params
                .resize(parameter_count, AbiParam::new(types::I64));
            context
                .func
                .signature
                .returns
                .push(AbiParam::new(types::I64));
            let mut builder_context = FunctionBuilderContext::new();
            let native_frame_params = native_frame_parameter_indices
                .get(&declaration)
                .cloned()
                .unwrap_or_default();
            lower_function(
                program,
                frame_layouts,
                reachable_function,
                &mut context.func,
                &mut builder_context,
                frontend_config,
                pointer_type,
                &mut module,
                &function_ids,
                host_call_id,
                string_literal_id,
                string_concat_id,
                integer_division_id,
                optional_int_unwrap_id,
                optional_int_wrap_id,
                string_compare_id,
                int_array_literal_id,
                int_array_index_id,
                string_array_literal_id,
                string_array_index_id,
                array_length_id,
                value_array_literal_id,
                value_array_index_id,
                struct_literal_id,
                struct_field_id,
                struct_fields_id,
                struct_set_id,
                enum_construct_id,
                enum_tag_id,
                enum_payload_id,
                struct_array_literal_id,
                struct_array_index_id,
                array_append_id,
                array_set_id,
                closure_create_id,
                closure_captures_id,
                closure_target_id,
                cell_create_id,
                cell_load_id,
                cell_store_id,
                global_load_id,
                global_store_id,
                frame_enter_id,
                frame_leave_id,
                suspend_id,
                resume_value_id,
                create_task_id,
                suspensions,
                call_continuations,
                safepoints,
                terminator_safepoints,
                frame_plans_by_declaration
                    .get(&declaration)
                    .expect("reachable declaration has a checked frame plan"),
                callable_facts
                    .get(&declaration)
                    .expect("compiled declaration has callable analysis"),
                &native_frame_params,
                &native_frame_parameter_indices,
                &native_frame_return_declarations,
                &native_activation_declarations,
            )?;
            module
                .define_function(function_id, &mut context)
                .map_err(|error| {
                    NativeCompileError::new(
                        reachable_function.module,
                        None,
                        format!("native function {function_id:?} failed verification: {error:?}"),
                    )
                })?;
            #[cfg(all(
                feature = "solution-native-baseline",
                feature = "execution-diagnostics"
            ))]
            let (code_size, arm64_call_relocations) = context
                .compiled_code()
                .map(|compiled| {
                    (
                        compiled.code_buffer().len(),
                        compiled
                            .buffer
                            .relocs()
                            .iter()
                            .filter(|relocation| relocation.kind == Reloc::Arm64Call)
                            .count(),
                    )
                })
                .unwrap_or((0, 0));
            #[cfg(all(
                feature = "solution-native-baseline",
                feature = "execution-diagnostics"
            ))]
            diagnostic_jit_functions.push((
                declaration,
                function_id,
                code_size,
                arm64_call_relocations,
            ));
            module.clear_context(&mut context);
        }

        let entry_declaration =
            native_function_identity(function).expect("native entry has a stable identity");
        let mut wrapper_declarations = vec![entry_declaration];
        #[cfg(feature = "solution-native-baseline")]
        wrapper_declarations.reserve(async_dependencies.len());
        #[cfg(feature = "solution-native-baseline")]
        wrapper_declarations.extend(
            async_dependencies
                .iter()
                .copied()
                .filter(|declaration| function_ids.contains_key(declaration)),
        );
        wrapper_declarations.sort_unstable_by_key(|declaration| {
            (declaration.module.index(), declaration.item_index)
        });
        wrapper_declarations.dedup();
        let mut entry_wrapper_ids = HashMap::with_capacity(wrapper_declarations.len());
        for wrapper_declaration in wrapper_declarations {
            let wrapper_function =
                functions
                    .get(&wrapper_declaration)
                    .copied()
                    .ok_or_else(|| {
                        NativeCompileError::new(
                            wrapper_declaration.module,
                            None,
                            "native activation has no checked function body".to_owned(),
                        )
                    })?;
            let entry_id = function_ids[&wrapper_declaration];
            let entry_suspensions = suspensions_by_declaration
                .get(&wrapper_declaration)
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
            let wrapper_name = format!(
                "vj_native_entry_abi_v2_{}_{}",
                wrapper_declaration.module.index(),
                wrapper_declaration.item_index
            );
            let entry_wrapper_id = module
                .declare_function(&wrapper_name, Linkage::Local, &entry_signature)
                .map_err(|error| {
                    NativeCompileError::new(wrapper_function.module, None, error.to_string())
                })?;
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
            let activation_status = wrapper
                .ins()
                .iconst(types::I32, i64::from(VjStatus::ACTIVATION.0));
            let failed_block = wrapper.create_block();
            let frame_state_offset =
                i32::try_from(std::mem::offset_of!(VjNativeFrame, resume_state)).map_err(|_| {
                    NativeCompileError::new(
                        wrapper_function.module,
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
            if entry_suspensions.is_empty()
                && frame_plans_by_declaration[&wrapper_declaration]
                    .call_continuations
                    .is_empty()
            {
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
                        wrapper_function.module,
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
            let values_offset = i32::try_from(std::mem::offset_of!(VjNativeFrame, values))
                .map_err(|_| {
                    NativeCompileError::new(
                        wrapper_function.module,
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
            let slot_tags_offset =
                i32::try_from(std::mem::offset_of!(VjNativeFrame, slot_tags)).map_err(|_| {
                    NativeCompileError::new(
                        wrapper_function.module,
                        None,
                        "native frame slot-tags offset exceeds Cranelift range".to_owned(),
                    )
                })?;
            let slot_tags_pointer = wrapper.ins().load(
                pointer_type,
                MemFlagsData::trusted(),
                frame_pointer,
                slot_tags_offset,
            );
            let initialized_offset =
                i32::try_from(std::mem::offset_of!(VjNativeFrame, initialized)).map_err(|_| {
                    NativeCompileError::new(
                        wrapper_function.module,
                        None,
                        "native frame initialized offset exceeds Cranelift range".to_owned(),
                    )
                })?;
            let initialized_pointer = wrapper.ins().load(
                pointer_type,
                MemFlagsData::trusted(),
                frame_pointer,
                initialized_offset,
            );
            let no_value_slots = wrapper.ins().icmp_imm_s(IntCC::Equal, slot_count, 0);
            let has_value_slots = wrapper.ins().icmp_imm_s(IntCC::NotEqual, values_pointer, 0);
            let has_slot_tags =
                wrapper
                    .ins()
                    .icmp_imm_s(IntCC::NotEqual, slot_tags_pointer, 0);
            let has_initialized =
                wrapper
                    .ins()
                    .icmp_imm_s(IntCC::NotEqual, initialized_pointer, 0);
            let expected_slot_count = i32::try_from(
                frame_plans_by_declaration[&wrapper_declaration]
                    .continuation
                    .slot_count,
            )
            .map_err(|_| {
                NativeCompileError::new(
                    wrapper_function.module,
                    None,
                    "native continuation slot count exceeds Cranelift range".to_owned(),
                )
            })?;
            let slot_count_matches =
                wrapper
                    .ins()
                    .icmp_imm_s(IntCC::Equal, slot_count, i64::from(expected_slot_count));
            let values_and_tags = wrapper.ins().band(has_value_slots, has_slot_tags);
            let all_storage = wrapper.ins().band(values_and_tags, has_initialized);
            let storage_valid = wrapper.ins().bor(no_value_slots, all_storage);
            let slots_valid = wrapper.ins().band(storage_valid, slot_count_matches);
            let slots_valid_block = wrapper.create_block();
            wrapper
                .ins()
                .brif(slots_valid, slots_valid_block, &[], failed_block, &[]);
            wrapper.switch_to_block(slots_valid_block);

            let argument_count_offset =
                i32::try_from(std::mem::offset_of!(VjNativeFrame, argument_count)).map_err(
                    |_| {
                        NativeCompileError::new(
                            wrapper_function.module,
                            None,
                            "native frame argument-count offset exceeds Cranelift range".to_owned(),
                        )
                    },
                )?;
            let argument_count = wrapper.ins().load(
                types::I32,
                MemFlagsData::trusted(),
                frame_pointer,
                argument_count_offset,
            );
            let expected_argument_count =
                i32::try_from(wrapper_function.parameters.len() + wrapper_function.captures.len())
                    .map_err(|_| {
                        NativeCompileError::new(
                            wrapper_function.module,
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
                        wrapper_function.module,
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
            if !wrapper_function.parameters.is_empty() {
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

            let mut native_arguments = Vec::with_capacity(wrapper_function.parameters.len());
            for (index, parameter) in wrapper_function.parameters.iter().enumerate() {
                let byte_offset = index
                    .checked_mul(std::mem::size_of::<VjValue>())
                    .ok_or_else(|| {
                        NativeCompileError::new(
                            wrapper_function.module,
                            None,
                            "native argument offset overflow".to_owned(),
                        )
                    })?;
                let offset = i32::try_from(byte_offset).map_err(|_| {
                    NativeCompileError::new(
                        wrapper_function.module,
                        None,
                        "native argument offset exceeds Cranelift range".to_owned(),
                    )
                })?;
                let value_pointer = wrapper
                    .ins()
                    .iadd_imm_s(arguments_pointer, i64::from(offset));
                let expected_tag = native_value_tag(program, parameter.ty).ok_or_else(|| {
                    NativeCompileError::new(
                        wrapper_function.module,
                        None,
                        "native entry parameter has an unsupported value type".to_owned(),
                    )
                })?;
                let tag_offset =
                    i32::try_from(std::mem::offset_of!(VjValue, tag)).map_err(|_| {
                        NativeCompileError::new(
                            wrapper_function.module,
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
                let tag_matches = if is_function_type(program, parameter.ty) {
                    let direct = wrapper.ins().icmp_imm_s(
                        IntCC::Equal,
                        tag,
                        i64::from(VJ_VALUE_FUNCTION_ID),
                    );
                    let closure = wrapper.ins().icmp_imm_s(
                        IntCC::Equal,
                        tag,
                        i64::from(VJ_VALUE_HEAP_HANDLE),
                    );
                    wrapper.ins().bor(direct, closure)
                } else {
                    wrapper
                        .ins()
                        .icmp_imm_s(IntCC::Equal, tag, i64::from(expected_tag))
                };
                let tag_valid_block = wrapper.create_block();
                wrapper
                    .ins()
                    .brif(tag_matches, tag_valid_block, &[], failed_block, &[]);
                wrapper.switch_to_block(tag_valid_block);
                let auxiliary_offset = i32::try_from(std::mem::offset_of!(VjValue, auxiliary))
                    .map_err(|_| {
                        NativeCompileError::new(
                            wrapper_function.module,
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
                let payload_offset = i32::try_from(std::mem::offset_of!(VjValue, payload))
                    .map_err(|_| {
                        NativeCompileError::new(
                            wrapper_function.module,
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
            for (capture_index, capture) in wrapper_function.captures.iter().enumerate() {
                let index = wrapper_function.parameters.len() + capture_index;
                let byte_offset = index
                    .checked_mul(std::mem::size_of::<VjValue>())
                    .ok_or_else(|| {
                        NativeCompileError::new(
                            wrapper_function.module,
                            None,
                            "native capture offset overflow".to_owned(),
                        )
                    })?;
                let offset = i32::try_from(byte_offset).map_err(|_| {
                    NativeCompileError::new(
                        wrapper_function.module,
                        None,
                        "native capture offset exceeds Cranelift range".to_owned(),
                    )
                })?;
                let value_pointer = wrapper
                    .ins()
                    .iadd_imm_s(arguments_pointer, i64::from(offset));
                let expected_tag = if capture.mode == crate::typed_hir::CaptureMode::SharedCell {
                    VJ_VALUE_HEAP_HANDLE
                } else {
                    native_value_tag(program, capture.ty).ok_or_else(|| {
                        NativeCompileError::new(
                            wrapper_function.module,
                            None,
                            "native closure capture has an unsupported value type".to_owned(),
                        )
                    })?
                };
                let tag_offset =
                    i32::try_from(std::mem::offset_of!(VjValue, tag)).map_err(|_| {
                        NativeCompileError::new(
                            wrapper_function.module,
                            None,
                            "native capture tag offset exceeds Cranelift range".to_owned(),
                        )
                    })?;
                let tag = wrapper.ins().load(
                    types::I32,
                    MemFlagsData::trusted(),
                    value_pointer,
                    tag_offset,
                );
                let tag_matches = if is_function_type(program, capture.ty) {
                    let direct = wrapper.ins().icmp_imm_s(
                        IntCC::Equal,
                        tag,
                        i64::from(VJ_VALUE_FUNCTION_ID),
                    );
                    let closure = wrapper.ins().icmp_imm_s(
                        IntCC::Equal,
                        tag,
                        i64::from(VJ_VALUE_HEAP_HANDLE),
                    );
                    wrapper.ins().bor(direct, closure)
                } else {
                    wrapper
                        .ins()
                        .icmp_imm_s(IntCC::Equal, tag, i64::from(expected_tag))
                };
                let tag_valid_block = wrapper.create_block();
                wrapper
                    .ins()
                    .brif(tag_matches, tag_valid_block, &[], failed_block, &[]);
                wrapper.switch_to_block(tag_valid_block);
                let auxiliary_offset = i32::try_from(std::mem::offset_of!(VjValue, auxiliary))
                    .map_err(|_| {
                        NativeCompileError::new(
                            wrapper_function.module,
                            None,
                            "native capture auxiliary offset exceeds Cranelift range".to_owned(),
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
                let payload_offset = i32::try_from(std::mem::offset_of!(VjValue, payload))
                    .map_err(|_| {
                        NativeCompileError::new(
                            wrapper_function.module,
                            None,
                            "native capture payload offset exceeds Cranelift range".to_owned(),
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
            let result_tag =
                native_result_tag(program, wrapper_function.result).ok_or_else(|| {
                    NativeCompileError::new(
                        wrapper_function.module,
                        None,
                        "native entry result has an unsupported value type".to_owned(),
                    )
                })?;
            let context_status_offset =
                i32::try_from(std::mem::offset_of!(NativeRuntimeContext, status)).map_err(
                    |_| {
                        NativeCompileError::new(
                            wrapper_function.module,
                            None,
                            "native context status offset exceeds Cranelift range".to_owned(),
                        )
                    },
                )?;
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
            let context_is_pending = wrapper.ins().icmp_imm_s(
                IntCC::Equal,
                runtime_status,
                i64::from(VjStatus::PENDING.0),
            );
            let pending_block = wrapper.create_block();
            let check_activation_block = wrapper.create_block();
            wrapper.ins().brif(
                context_is_pending,
                pending_block,
                &[],
                check_activation_block,
                &[],
            );
            wrapper.switch_to_block(pending_block);
            wrapper.ins().return_(&[pending_status]);
            wrapper.switch_to_block(check_activation_block);
            let context_is_activation = wrapper.ins().icmp_imm_s(
                IntCC::Equal,
                runtime_status,
                i64::from(NATIVE_ACTIVATION_STATUS),
            );
            let activation_block = wrapper.create_block();
            wrapper.ins().brif(
                context_is_activation,
                activation_block,
                &[],
                failed_block,
                &[],
            );
            wrapper.switch_to_block(activation_block);
            wrapper.ins().return_(&[activation_status]);
            wrapper.switch_to_block(write_result_block);
            let result_offset = i32::try_from(std::mem::offset_of!(VjNativeFrame, result))
                .map_err(|_| {
                    NativeCompileError::new(
                        wrapper_function.module,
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
                .map_err(|error| {
                    NativeCompileError::new(wrapper_function.module, None, error.to_string())
                })?;
            #[cfg(all(
                feature = "solution-native-baseline",
                feature = "execution-diagnostics"
            ))]
            let (entry_wrapper_code_size, entry_wrapper_arm64_call_relocations) = wrapper_context
                .compiled_code()
                .map(|compiled| {
                    (
                        compiled.code_buffer().len(),
                        compiled
                            .buffer
                            .relocs()
                            .iter()
                            .filter(|relocation| relocation.kind == Reloc::Arm64Call)
                            .count(),
                    )
                })
                .unwrap_or((0, 0));
            module.clear_context(&mut wrapper_context);
            #[cfg(all(
                feature = "solution-native-baseline",
                feature = "execution-diagnostics"
            ))]
            {
                eprintln!(
                    "[VJ_CRANELIFT_FUNCTION_MAP] module={} declaration={}:{} name=entry-wrapper code_size={} arm64_call_relocations={} reserved_veneer_bytes={}",
                    wrapper_declaration.module.index(),
                    wrapper_declaration.item_index,
                    entry_wrapper_code_size,
                    entry_wrapper_arm64_call_relocations,
                    entry_wrapper_arm64_call_relocations * 24,
                );
            }

            entry_wrapper_ids.insert(wrapper_declaration, entry_wrapper_id);
        }
        module
            .finalize_definitions()
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        #[cfg(all(
            feature = "solution-native-baseline",
            feature = "execution-diagnostics"
        ))]
        for (declaration, function_id, code_size, arm64_call_relocations) in
            &diagnostic_jit_functions
        {
            let address = module.get_finalized_function(*function_id) as usize;
            let name = program
                .diagnostic_function_name(*declaration)
                .unwrap_or("<synthetic>");
            eprintln!(
                "[VJ_CRANELIFT_FUNCTION_MAP] module={} declaration={} name={} address=0x{address:x} code_size={code_size} arm64_call_relocations={arm64_call_relocations} reserved_veneer_bytes={}",
                declaration.module.index(),
                declaration.item_index,
                name,
                arm64_call_relocations * 24,
            );
        }

        let entry_steps = entry_wrapper_ids
            .into_iter()
            .map(|(declaration, wrapper_id)| {
                let address = module.get_finalized_function(wrapper_id);
                // SAFETY: The wrapper was emitted for the checked function's
                // exact VjNativeStepFn ABI and the owning JIT module is retained.
                let step = unsafe { std::mem::transmute::<*const u8, VjNativeStepFn>(address) };
                (declaration, step)
            })
            .collect::<HashMap<_, _>>();
        let entry = entry_steps[&entry_declaration];
        #[cfg(feature = "solution-native-baseline")]
        let task_entries = entry_steps
            .into_iter()
            .map(|(declaration, step)| {
                let wrapped_function = functions[&declaration];
                let mut cancellation_resume_states = HashMap::new();
                for block in &wrapped_function.blocks {
                    if matches!(&block.terminator, CfgTerminator::Suspend { .. }) {
                        let resume_state = u32::try_from(block.id.0)
                            .ok()
                            .and_then(|state| state.checked_add(1))
                            .ok_or_else(|| {
                                NativeCompileError::new(
                                    wrapped_function.module,
                                    None,
                                    "native cancellation state identity overflow".to_owned(),
                                )
                            })?;
                        let cancel_state = native_cancellation_resume_state(
                            wrapped_function.module,
                            wrapped_function.blocks.len(),
                            block.id,
                        )?;
                        cancellation_resume_states.insert(resume_state, cancel_state);
                    }
                }
                Ok((
                    declaration,
                    NativeTaskEntry {
                        step,
                        continuation_slot_count: frame_plans_by_declaration
                            .get(&declaration)
                            .map_or(0, |plan| plan.continuation.slot_count),
                        continuation_slot_tags: frame_plans_by_declaration
                            .get(&declaration)
                            .map(|plan| Arc::from(plan.continuation.slot_tags.clone()))
                            .unwrap_or_else(|| Arc::from([])),
                        cancellation_resume_states: Arc::new(cancellation_resume_states),
                        allows_sync_call: !wrapped_function.asynchronous
                            && native_activation_declarations.contains(&declaration),
                    },
                ))
            })
            .collect::<Result<HashMap<_, _>, NativeCompileError>>()?;
        #[cfg(feature = "solution-native-baseline")]
        let compiled_code: Vec<NativeCompiledCode> = reachable
            .iter()
            .enumerate()
            .filter_map(|(_, reachable_function)| {
                let declaration = native_function_identity(reachable_function)
                    .expect("reachable function has a stable identity");
                if reusable_declarations.contains(&declaration) {
                    return None;
                }
                Some(NativeCompiledCode {
                    declaration,
                    callable_targets: callable_facts
                        .get(&declaration)
                        .cloned()
                        .unwrap_or_default(),
                    inputs: callable_inputs
                        .get(&declaration)
                        .cloned()
                        .unwrap_or_default(),
                    frame_parameter_indices: native_frame_parameter_indices
                        .get(&declaration)
                        .cloned()
                        .unwrap_or_default(),
                    frame_return: native_frame_return_declarations.contains(&declaration),
                    direct_callee_frame_abis: native_direct_callee_frame_abis(
                        reachable_function,
                        declaration,
                        callable_facts,
                        &native_frame_parameter_indices,
                        &native_frame_return_declarations,
                    ),
                    address: module.get_finalized_function(function_ids[&declaration]) as usize,
                })
            })
            .collect();
        #[cfg(not(feature = "solution-native-baseline"))]
        let compiled_code = Vec::new();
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
        let mut cancellation_resume_states = HashMap::new();
        for block in &function.blocks {
            if matches!(&block.terminator, CfgTerminator::Suspend { .. }) {
                let resume_state = u32::try_from(block.id.0)
                    .ok()
                    .and_then(|state| state.checked_add(1))
                    .ok_or_else(|| {
                        NativeCompileError::new(
                            function.module,
                            None,
                            "native cancellation state identity overflow".to_owned(),
                        )
                    })?;
                let cancel_state = native_cancellation_resume_state(
                    function.module,
                    function.blocks.len(),
                    block.id,
                )?;
                cancellation_resume_states.insert(resume_state, cancel_state);
            }
        }
        Ok(Self {
            module,
            entry,
            parameter_tags,
            result_tag,
            continuation_slot_count: frame_plans_by_declaration
                .get(&entry_declaration)
                .map_or(0, |plan| plan.continuation.slot_count),
            continuation_slot_tags: frame_plans_by_declaration
                .get(&entry_declaration)
                .map(|plan| Arc::from(plan.continuation.slot_tags.clone()))
                .unwrap_or_else(|| Arc::from([])),
            cancellation_resume_states: Arc::new(cancellation_resume_states),
            #[cfg(feature = "solution-native-baseline")]
            task_entries,
            #[cfg(feature = "solution-native-baseline")]
            async_dependencies,
            #[cfg(feature = "solution-native-baseline")]
            async_dependency_aggregate_targets,
            compiled_code,
        })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn entry_step(&self) -> VjNativeStepFn {
        self.entry
    }

    #[cfg(any(feature = "solution-native-baseline", feature = "solution-tiered-jit"))]
    pub(crate) fn new_activation(&self) -> NativeActivation {
        NativeActivation {
            cancellation_resume_states: self.cancellation_resume_states.clone(),
            slot_tags: Arc::clone(&self.continuation_slot_tags),
            ..NativeActivation::with_slot_count(self.continuation_slot_count)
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
            defer_async_child: 0,
            defer_call_result: 0,
            pending_async_child: None,
            pending_call_result: 0,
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
        if status == VjStatus::FAILED && context.status == VjStatus::OK.0 {
            context.status = VjStatus::FAILED.0;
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
    function_target_values: &HashMap<CfgValueId, Vec<DeclarationId>>,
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
    } else if is_builtin(program, Some(result.ty), BuiltinType::Void) {
        VJ_VALUE_NULL
    } else if is_builtin(program, Some(result.ty), BuiltinType::String)
        || is_builtin(program, Some(result.ty), BuiltinType::Bytes)
        || is_native_optional_heap_value(program, result.ty)
        || is_native_int_array(program, result.ty)
        || is_native_string_array(program, result.ty)
        || is_native_function_array(program, result.ty)
        || is_native_struct_array(program, result.ty)
        || is_native_generic_array(program, result.ty)
        || is_native_payload_enum(program, result.ty)
        || is_native_supported_struct(program, result.ty)
        || is_native_supported_external_struct(program, result.ty)
    {
        VJ_VALUE_HEAP_HANDLE
    } else if is_task_type(program, result.ty) {
        VJ_VALUE_TASK_HANDLE
    } else {
        return Err(fail(
            "native host calls currently support Void, Int, Bool, String, Bytes, supported heap values, and Task results",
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
            } else if is_function_type(program, argument_type) {
                let Some(targets) = function_target_values.get(&argument.value.id) else {
                    return Err(fail(
                        "native host function argument has no checked callable target summary",
                    ));
                };
                if targets.is_empty() {
                    return Err(fail(
                        "native host function argument has an empty checked callable target summary",
                    ));
                }
                let all_targets_match = targets.iter().all(|declaration| {
                    find_declaration(program, *declaration).is_some_and(|target| {
                        if target.declaration == Some(*declaration) && target.captures.is_empty() {
                            native_function_type_matches(program, argument_type, *declaration)
                        } else {
                            native_closure_signature_matches(program, argument_type, target)
                        }
                    })
                });
                if !all_targets_match {
                    return Err(fail(
                        "native host function argument target set does not match its checked function type",
                    ));
                }
                // The checked callable value carries the selected runtime
                // identity (and, for closures, its owner-managed environment).
                // Static target analysis validates every possible signature;
                // it must not replace a dynamically selected callback with one
                // arbitrary candidate.
                (
                    VJ_VALUE_FUNCTION_ID,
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
            } else if native_value_tag(program, argument_type) == Some(VJ_VALUE_HEAP_HANDLE) {
                #[cfg(feature = "solution-native-baseline")]
                let heap_argument = (
                    VJ_VALUE_HEAP_HANDLE,
                    use_value(builder, value_variables, argument.value.id, function)
                        .map_err(|message| fail(&message))?,
                );
                #[cfg(not(feature = "solution-native-baseline"))]
                return Err(fail(
                    "native backend does not support heap-handle arguments",
                ));
                #[cfg(feature = "solution-native-baseline")]
                heap_argument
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
    argument_tags: &[u32],
    shared_cell_arguments: &[bool],
    pointer_type: types::Type,
    module: &mut JITModule,
    create_task_id: FuncId,
    native_context: cranelift_codegen::ir::Value,
    defer_child: bool,
    call_result: bool,
    builder: &mut FunctionBuilder<'_>,
) -> Result<cranelift_codegen::ir::Value, NativeCompileError> {
    let fail =
        |message: &str| NativeCompileError::new(function.module, Some(source), message.into());
    if argument_types.len() != argument_values.len()
        || argument_values.len() != argument_tags.len()
        || argument_values.len() != shared_cell_arguments.len()
    {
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
        for (index, (((ty, payload), tag), shared_cell)) in argument_types
            .iter()
            .zip(argument_values)
            .zip(argument_tags)
            .zip(shared_cell_arguments)
            .enumerate()
        {
            let type_matches = if *shared_cell {
                *tag == VJ_VALUE_HEAP_HANDLE
            } else {
                native_value_tag_matches_type(program, *ty, *tag)
            };
            if !type_matches
                || !matches!(
                    *tag,
                    VJ_VALUE_INT
                        | VJ_VALUE_BOOL
                        | VJ_VALUE_FLOAT64
                        | VJ_VALUE_HEAP_HANDLE
                        | VJ_VALUE_TASK_HANDLE
                        | VJ_VALUE_FUNCTION_ID
                )
            {
                return Err(fail(
                    "native async-call argument has no supported type-matched ABI tag",
                ));
            }
            let tag = *tag;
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
    let defer_offset = i32::try_from(std::mem::offset_of!(
        NativeRuntimeContext,
        defer_async_child
    ))
    .map_err(|_| fail("native child-handoff flag offset exceeds Cranelift range"))?;
    let defer_value = builder.ins().iconst(types::I32, i64::from(defer_child));
    builder.ins().store(
        MemFlagsData::trusted(),
        defer_value,
        native_context,
        defer_offset,
    );
    let call_result_offset = i32::try_from(std::mem::offset_of!(
        NativeRuntimeContext,
        defer_call_result
    ))
    .map_err(|_| fail("native call-result handoff flag offset exceeds Cranelift range"))?;
    let call_result_value = builder.ins().iconst(types::I32, i64::from(call_result));
    builder.ins().store(
        MemFlagsData::trusted(),
        call_result_value,
        native_context,
        call_result_offset,
    );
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
    let payload_offset = i32::try_from(std::mem::offset_of!(VjValue, payload))
        .map_err(|_| fail("native value payload offset exceeds Cranelift range"))?;
    Ok(builder.ins().load(
        types::I64,
        MemFlagsData::trusted(),
        result_pointer,
        payload_offset,
    ))
}

fn lower_native_closure_captures(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    source: crate::syntax::Span,
    target: &TypedCfgFunction,
    closure: cranelift_codegen::ir::Value,
    native_context: cranelift_codegen::ir::Value,
    pointer_type: types::Type,
    module: &mut JITModule,
    helper_id: FuncId,
    error_block: cranelift_codegen::ir::Block,
    builder: &mut FunctionBuilder<'_>,
) -> Result<Vec<(cranelift_codegen::ir::Value, u32, bool)>, NativeCompileError> {
    let fail =
        |message: &str| NativeCompileError::new(function.module, Some(source), message.to_owned());
    let code = target
        .closure_code
        .ok_or_else(|| fail("captured native target has no checked closure identity"))?;
    let capture_count = u32::try_from(target.captures.len())
        .ok()
        .filter(|count| *count > 0 && *count <= 1024)
        .ok_or_else(|| fail("native closure capture count exceeds the checked ABI limit"))?;
    let byte_size = target
        .captures
        .len()
        .checked_mul(std::mem::size_of::<u64>())
        .and_then(|size| u32::try_from(size).ok())
        .ok_or_else(|| fail("native closure capture frame exceeds ABI range"))?;
    let capture_frame = builder.create_sized_stack_slot(StackSlotData::new(
        StackSlotKind::ExplicitSlot,
        byte_size,
        3,
    ));
    let output = builder.ins().stack_addr(pointer_type, capture_frame, 0);
    let module_index = u32::try_from(code.module.index())
        .map_err(|_| fail("native closure module index exceeds ABI range"))?;
    let span_start = u32::try_from(code.span.start)
        .map_err(|_| fail("native closure span start exceeds ABI range"))?;
    let span_end = u32::try_from(code.span.end)
        .map_err(|_| fail("native closure span end exceeds ABI range"))?;
    let helper = module.declare_func_in_func(helper_id, builder.func);
    let module_value = builder.ins().iconst(types::I32, i64::from(module_index));
    let span_start_value = builder.ins().iconst(types::I32, i64::from(span_start));
    let span_end_value = builder.ins().iconst(types::I32, i64::from(span_end));
    let count_value = builder.ins().iconst(types::I32, i64::from(capture_count));
    let call = builder.ins().call(
        helper,
        &[
            native_context,
            closure,
            module_value,
            span_start_value,
            span_end_value,
            output,
            count_value,
        ],
    );
    if builder.inst_results(call).is_empty() {
        return Err(fail("native closure capture batch returned no status"));
    }
    guard_native_status(builder, native_context, error_block);

    target
        .captures
        .iter()
        .enumerate()
        .map(|(index, capture)| {
            let shared = capture.mode == crate::typed_hir::CaptureMode::SharedCell;
            let tag = if shared {
                Some(VJ_VALUE_HEAP_HANDLE)
            } else {
                native_closure_capture_value_tag(program, capture.ty)
            }
            .filter(|tag| {
                matches!(
                    *tag,
                    VJ_VALUE_INT
                        | VJ_VALUE_BOOL
                        | VJ_VALUE_FLOAT64
                        | VJ_VALUE_HEAP_HANDLE
                        | VJ_VALUE_TASK_HANDLE
                        | VJ_VALUE_FUNCTION_ID
                )
            })
            .ok_or_else(|| {
                fail(&format!(
                    "native closure target capture {index} has no supported checked ABI type"
                ))
            })?;
            let offset = index
                .checked_mul(std::mem::size_of::<u64>())
                .and_then(|offset| i32::try_from(offset).ok())
                .ok_or_else(|| fail("native closure capture offset exceeds ABI range"))?;
            let payload = builder
                .ins()
                .load(types::I64, MemFlagsData::trusted(), output, offset);
            Ok((payload, tag, shared))
        })
        .collect()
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
    owner_arguments: &[Option<cranelift_codegen::ir::Value>],
    function_ids: &HashMap<DeclarationId, FuncId>,
    pointer_type: types::Type,
    module: &mut JITModule,
    native_context: cranelift_codegen::ir::Value,
    closure_captures_id: FuncId,
    closure_target_id: FuncId,
    frame_enter_id: FuncId,
    frame_leave_id: FuncId,
    create_task_id: FuncId,
    error_block: cranelift_codegen::ir::Block,
    function_target_values: &HashMap<CfgValueId, Vec<DeclarationId>>,
    native_activation_declarations: &HashSet<DeclarationId>,
    root_layout: Option<&NativeRootLayout>,
    safepoint_root_count: usize,
    builder: &mut FunctionBuilder<'_>,
) -> Result<cranelift_codegen::ir::Value, NativeCompileError> {
    let fail =
        |message: &str| NativeCompileError::new(caller.module, Some(source), message.to_owned());
    if targets.len() < 2 {
        return Err(fail(
            "native dynamic-call lowering requires multiple targets",
        ));
    }
    let task_result = match program.types().get(result.ty) {
        Ok(TypeKind::Task(inner)) => Some(*inner),
        _ => None,
    };
    if task_result.is_none()
        && !is_builtin(program, Some(result.ty), BuiltinType::Int)
        && !is_builtin(program, Some(result.ty), BuiltinType::Bool)
    {
        return Err(fail(
            "native multi-target calls currently require Int, Bool, or supported Task results",
        ));
    }
    for target_id in targets {
        let target = find_declaration(program, *target_id)
            .ok_or_else(|| fail("native dynamic-call target is not a checked function"))?;
        if target.captures.iter().any(|capture| {
            if is_function_type(program, capture.ty) {
                // A captured callable can be either a direct function ID or
                // an owner-managed closure handle. The closure-capture helper
                // decodes it against this checked function type at runtime.
                return false;
            }
            let supported = match capture.mode {
                crate::typed_hir::CaptureMode::SharedCell => native_value_tag(program, capture.ty)
                    .is_some_and(|tag| {
                        matches!(
                            tag,
                            VJ_VALUE_INT
                                | VJ_VALUE_BOOL
                                | VJ_VALUE_FLOAT64
                                | VJ_VALUE_HEAP_HANDLE
                                | VJ_VALUE_TASK_HANDLE
                                | VJ_VALUE_FUNCTION_ID
                        )
                    }),
                crate::typed_hir::CaptureMode::Value => native_value_tag(program, capture.ty)
                    .is_some_and(|tag| {
                        matches!(
                            tag,
                            VJ_VALUE_INT
                                | VJ_VALUE_BOOL
                                | VJ_VALUE_FLOAT64
                                | VJ_VALUE_HEAP_HANDLE
                                | VJ_VALUE_TASK_HANDLE
                        )
                    }),
            };
            !supported
        }) {
            return Err(fail(
                "native dynamic closure calls require supported typed captures",
            ));
        }
        if target.parameters.len() != arguments.len()
            || if target.asynchronous {
                task_result.is_none() || target.result != task_result
            } else {
                target.result != Some(result.ty)
            }
        {
            return Err(fail(&format!(
                "native dynamic-call target {:?} has an incompatible signature: async={}, parameters={}, result={:?}, expected async task result {:?} with {} arguments",
                target_id,
                target.asynchronous,
                target.parameters.len(),
                target.result,
                task_result,
                arguments.len(),
            )));
        }
        for (parameter, argument) in target.parameters.iter().zip(arguments) {
            if parameter.ty != argument.value.ty
                || !native_value_tag(program, parameter.ty).is_some_and(|tag| {
                    matches!(
                        tag,
                        VJ_VALUE_INT
                            | VJ_VALUE_BOOL
                            | VJ_VALUE_FLOAT64
                            | VJ_VALUE_HEAP_HANDLE
                            | VJ_VALUE_TASK_HANDLE
                            | VJ_VALUE_FUNCTION_ID
                    )
                })
            {
                return Err(fail(
                    "native multi-target calls require matching supported scalar, heap, or function arguments",
                ));
            }
        }
        if !target.asynchronous && !function_ids.contains_key(target_id) {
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
    if owner_arguments.len() != native_arguments.len() {
        return Err(fail("native dynamic-call owner argument layout is inconsistent"));
    }
    let native_argument_tags = arguments
        .iter()
        .map(|argument| {
            let tag = if is_function_type(program, argument.value.ty) {
                native_value_tag_with_targets(
                    program,
                    caller,
                    &argument.value,
                    function_target_values,
                )
            } else {
                native_value_tag(program, argument.value.ty)
            };
            tag.filter(|tag| {
                matches!(
                    *tag,
                    VJ_VALUE_INT
                        | VJ_VALUE_BOOL
                        | VJ_VALUE_FLOAT64
                        | VJ_VALUE_HEAP_HANDLE
                        | VJ_VALUE_TASK_HANDLE
                        | VJ_VALUE_FUNCTION_ID
                ) && native_value_tag_matches_type(program, argument.value.ty, *tag)
            })
            .ok_or_else(|| {
                fail("native dynamic-call argument has no supported type-matched ABI tag")
            })
        })
        .collect::<Result<Vec<_>, _>>()?;
    let dispatch_identity = if targets.iter().any(|target| {
        find_declaration(program, *target).is_some_and(|function| function.closure_code.is_some())
    }) {
        let helper = module.declare_func_in_func(closure_target_id, builder.func);
        let call = builder.ins().call(helper, &[native_context, callee_value]);
        guard_native_status(builder, native_context, error_block);
        *builder
            .inst_results(call)
            .first()
            .ok_or_else(|| fail("native closure target helper returned no identity"))?
    } else {
        callee_value
    };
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
        let target_function = find_declaration(program, *target)
            .ok_or_else(|| fail("native dynamic-call target disappeared during lowering"))?;
        let target_id = VjValue::function_id(module_index, declaration_index);
        let matches_target =
            builder
                .ins()
                .icmp_imm_s(IntCC::Equal, dispatch_identity, target_id.payload as i64);
        builder
            .ins()
            .brif(matches_target, target_block, &[], fallthrough, &[]);

        builder.switch_to_block(target_block);
        let mut target_arguments = native_arguments.clone();
        if target_function.asynchronous || native_activation_declarations.contains(target) {
            for (argument, owner) in target_arguments.iter_mut().zip(owner_arguments) {
                if let Some(owner) = owner {
                    *argument = *owner;
                }
            }
        }
        let mut target_argument_types = arguments
            .iter()
            .map(|argument| argument.value.ty)
            .collect::<Vec<_>>();
        let mut target_argument_tags = native_argument_tags.clone();
        let mut target_shared_cell_arguments = vec![false; target_arguments.len()];
        let mut captured_root_count = 0;
        if !target_function.captures.is_empty() {
            let captures = lower_native_closure_captures(
                program,
                caller,
                source,
                target_function,
                callee_value,
                native_context,
                pointer_type,
                module,
                closure_captures_id,
                error_block,
                builder,
            )?;
            for (capture, (value, capture_tag, shared)) in
                target_function.captures.iter().zip(captures)
            {
                append_native_safepoint_root(
                    caller,
                    source,
                    root_layout,
                    safepoint_root_count + captured_root_count,
                    capture_tag,
                    value,
                    builder,
                )?;
                captured_root_count += 1;
                target_arguments.push(value);
                target_argument_types.push(capture.ty);
                target_argument_tags.push(capture_tag);
                target_shared_cell_arguments.push(shared);
            }
        }
        let value = if target_function.asynchronous {
            lower_native_task_call(
                program,
                caller,
                source,
                *target,
                &target_argument_types,
                &target_arguments,
                &target_argument_tags,
                &target_shared_cell_arguments,
                pointer_type,
                module,
                create_task_id,
                native_context,
                native_function_identity(caller).is_some_and(|declaration| {
                    native_activation_declarations.contains(&declaration)
                }),
                false,
                builder,
            )?
        } else if native_activation_declarations.contains(target) {
            // A synchronous callable that can hand off to async work needs
            // its own activation frame. Calling it directly would let its
            // function-local resume state overwrite the caller's frame state
            // and resume the parent CFG at an unrelated program counter.
            lower_native_task_call(
                program,
                caller,
                source,
                *target,
                &target_argument_types,
                &target_arguments,
                &target_argument_tags,
                &target_shared_cell_arguments,
                pointer_type,
                module,
                create_task_id,
                native_context,
                native_function_identity(caller).is_some_and(|declaration| {
                    native_activation_declarations.contains(&declaration)
                }),
                true,
                builder,
            )?
        } else {
            let frame_enter = module.declare_func_in_func(frame_enter_id, builder.func);
            let enter_call = builder.ins().call(frame_enter, &[native_context]);
            guard_native_status(builder, native_context, error_block);
            if builder.inst_results(enter_call).is_empty() {
                return Err(fail("native frame entry did not return a status"));
            }
            let target_id = function_ids[target];
            let target_ref = module.declare_func_in_func(target_id, builder.func);
            let mut call_arguments = Vec::with_capacity(target_arguments.len() + 1);
            call_arguments.push(native_context);
            call_arguments.extend(target_arguments.iter().copied());
            let call = builder.ins().call(target_ref, &call_arguments);
            let frame_leave = module.declare_func_in_func(frame_leave_id, builder.func);
            builder.ins().call(frame_leave, &[native_context]);
            guard_native_status(builder, native_context, error_block);
            let Some(value) = builder.inst_results(call).first().copied() else {
                return Err(fail("native dynamic target call returned no value"));
            };
            value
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
        .checked_mul(std::mem::size_of::<u64>())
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
    Ok(builder
        .ins()
        .load(types::I64, MemFlagsData::trusted(), pointer, 0))
}

fn native_frame_spill_is_initialized(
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
    let initialized_offset = i32::try_from(std::mem::offset_of!(VjNativeFrame, initialized))
        .map_err(|_| fail("native frame initialization offset exceeds Cranelift range"))?;
    let initialized_base = builder
        .ins()
        .load(pointer_type, MemFlagsData::trusted(), frame, initialized_offset);
    let byte_offset = i32::try_from(spill_index)
        .map_err(|_| fail("native spill initialization offset exceeds Cranelift range"))?;
    let pointer = builder
        .ins()
        .iadd_imm_s(initialized_base, i64::from(byte_offset));
    let initialized = builder
        .ins()
        .load(types::I8, MemFlagsData::trusted(), pointer, 0);
    Ok(builder
        .ins()
        .icmp_imm_s(IntCC::NotEqual, initialized, 0))
}

fn native_frame_spill_store(
    native_context: cranelift_codegen::ir::Value,
    pointer_type: types::Type,
    spill_index: usize,
    payload: cranelift_codegen::ir::Value,
    initialized: cranelift_codegen::ir::Value,
    function: &TypedCfgFunction,
    builder: &mut FunctionBuilder<'_>,
) -> Result<(), NativeCompileError> {
    let pointer =
        native_frame_spill_pointer(native_context, pointer_type, spill_index, function, builder)?;
    let fail = |message: &str| NativeCompileError::new(function.module, None, message.to_owned());
    let frame_offset = i32::try_from(std::mem::offset_of!(NativeRuntimeContext, frame))
        .map_err(|_| fail("native context frame offset exceeds Cranelift range"))?;
    let frame = builder.ins().load(
        pointer_type,
        MemFlagsData::trusted(),
        native_context,
        frame_offset,
    );
    let initialized_offset = i32::try_from(std::mem::offset_of!(VjNativeFrame, initialized))
        .map_err(|_| fail("native frame initialization offset exceeds Cranelift range"))?;
    let initialized_base = builder
        .ins()
        .load(pointer_type, MemFlagsData::trusted(), frame, initialized_offset);
    let byte_offset = i32::try_from(spill_index)
        .map_err(|_| fail("native spill initialization offset exceeds Cranelift range"))?;
    let initialized_pointer = builder
        .ins()
        .iadd_imm_s(initialized_base, i64::from(byte_offset));
    builder
        .ins()
        .store(MemFlagsData::trusted(), payload, pointer, 0);
    builder
        .ins()
        .store(MemFlagsData::trusted(), initialized, initialized_pointer, 0);
    Ok(())
}

fn native_inline_record_byte_offset(
    field: &crate::native_frame_layout::NativeFrameFieldLayout,
    function: &TypedCfgFunction,
) -> Result<i32, NativeCompileError> {
    usize::try_from(field.offset_words)
        .ok()
        .and_then(|words| words.checked_mul(std::mem::size_of::<u64>()))
        .and_then(|bytes| i32::try_from(bytes).ok())
        .ok_or_else(|| {
            NativeCompileError::new(
                function.module,
                None,
                "inline record field offset exceeds Cranelift range".to_owned(),
            )
        })
}

struct NativeOwnerRecordLeaf {
    output_index: usize,
    destination_word: usize,
    tagged: bool,
}

fn collect_native_owner_record_reads(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    source: crate::syntax::Span,
    type_id: crate::types::TypeId,
    owner_output_index: Option<u32>,
    base_word: usize,
    layouts: &crate::native_frame_layout::NativeFrameLayoutRegistry,
    reads: &mut Vec<NativeStructFieldRead>,
    leaves: &mut Vec<NativeOwnerRecordLeaf>,
) -> Result<(), NativeCompileError> {
    let fail =
        |message: &str| NativeCompileError::new(function.module, Some(source), message.into());
    let layout = layouts
        .record(type_id)
        .filter(|_| layouts.is_flat_projection_frame_record(type_id))
        .ok_or_else(|| fail("owner-form record has no checked flat projection-frame layout"))?;
    let Some(TypeKind::Nominal { declaration, .. }) = program.types().get(type_id).ok() else {
        return Err(fail("owner-form frame source is not a nominal record"));
    };
    let owner_module_index = u32::try_from(declaration.module.index())
        .map_err(|_| fail("native struct module index exceeds ABI range"))?;
    let owner_item_index = u32::try_from(declaration.item_index)
        .map_err(|_| fail("native struct declaration index exceeds ABI range"))?;
    let owner_type_index = u32::try_from(type_id.index())
        .map_err(|_| fail("native struct type index exceeds ABI range"))?;
    for field in layout.fields.iter() {
        let field_type_index = u32::try_from(field.type_id.index())
            .map_err(|_| fail("native struct field type exceeds ABI range"))?;
        let field_index = u32::try_from(field.index)
            .map_err(|_| fail("native struct field index exceeds ABI range"))?;
        let output_index = u32::try_from(reads.len())
            .map_err(|_| fail("native struct field output index exceeds ABI range"))?;
        reads.push(NativeStructFieldRead {
            owner_output_index: owner_output_index.unwrap_or(u32::MAX),
            owner_module_index,
            owner_item_index,
            owner_type_index,
            field_index,
            field_type_index,
        });
        let destination_word = base_word
            .checked_add(
                usize::try_from(field.offset_words)
                    .map_err(|_| fail("native nested frame offset is out of range"))?,
            )
            .ok_or_else(|| fail("native nested frame offset overflow"))?;
        match field.shape {
            crate::native_frame_layout::NativeFrameValueShape::Scalar
                if field.width_words == 1
                    && matches!(
                        program.types().get(field.type_id),
                        Ok(TypeKind::Builtin(
                            BuiltinType::Int | BuiltinType::Float | BuiltinType::Bool
                        ))
                    ) =>
            {
                leaves.push(NativeOwnerRecordLeaf {
                    output_index: usize::try_from(output_index)
                        .map_err(|_| fail("native record output index is out of range"))?,
                    destination_word,
                    tagged: false,
                });
            }
            crate::native_frame_layout::NativeFrameValueShape::Reference
                if field.width_words == 1
                    && native_value_tag(program, field.type_id) == Some(VJ_VALUE_HEAP_HANDLE) =>
            {
                leaves.push(NativeOwnerRecordLeaf {
                    output_index: usize::try_from(output_index)
                        .map_err(|_| fail("native record output index is out of range"))?,
                    destination_word,
                    tagged: false,
                });
            }
            crate::native_frame_layout::NativeFrameValueShape::Tagged
                if field.width_words == 2
                    && is_native_optional_string(program, field.type_id) =>
            {
                leaves.push(NativeOwnerRecordLeaf {
                    output_index: usize::try_from(output_index)
                        .map_err(|_| fail("native record output index is out of range"))?,
                    destination_word,
                    tagged: true,
                });
            }
            crate::native_frame_layout::NativeFrameValueShape::Record(nested)
                if nested == field.type_id
                    && layouts.is_inline_word_record(nested)
                    && layouts
                        .inline_word_types(nested)
                        .is_some_and(|words| words.len() == field.width_words as usize) =>
            {
                collect_native_owner_record_reads(
                    program,
                    function,
                    source,
                    nested,
                    Some(output_index),
                    destination_word,
                    layouts,
                    reads,
                    leaves,
                )?;
            }
            _ => {
                return Err(fail(
                    "owner-form frame materialization encountered a non-scalar field",
                ));
            }
        }
    }
    Ok(())
}

fn lower_native_owner_record_into_frame(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    source: crate::syntax::Span,
    type_id: crate::types::TypeId,
    owner: cranelift_codegen::ir::Value,
    base_word: usize,
    destination: cranelift_codegen::ir::StackSlot,
    layouts: &crate::native_frame_layout::NativeFrameLayoutRegistry,
    pointer_type: types::Type,
    module: &mut JITModule,
    struct_fields_id: FuncId,
    native_context: cranelift_codegen::ir::Value,
    error_block: cranelift_codegen::ir::Block,
    builder: &mut FunctionBuilder<'_>,
) -> Result<(), NativeCompileError> {
    let fail =
        |message: &str| NativeCompileError::new(function.module, Some(source), message.into());
    if !layouts.record(type_id).is_some_and(|layout| {
        layouts.is_flat_projection_frame_record(type_id)
            && native_projection_frame_record_supported(program, layout)
    }) {
        return Err(fail(
            "owner-form record has no supported checked projection-frame layout",
        ));
    }
    let mut reads = Vec::new();
    let mut leaves = Vec::new();
    collect_native_owner_record_reads(
        program,
        function,
        source,
        type_id,
        None,
        base_word,
        layouts,
        &mut reads,
        &mut leaves,
    )?;
    let field_count = u32::try_from(reads.len())
        .ok()
        .filter(|count| *count > 0 && *count <= 1024)
        .ok_or_else(|| fail("native record field count exceeds the checked ABI limit"))?;
    let descriptors_size = reads
        .len()
        .checked_mul(std::mem::size_of::<NativeStructFieldRead>())
        .and_then(|size| u32::try_from(size).ok())
        .ok_or_else(|| fail("native record field descriptors exceed ABI range"))?;
    let output_size = reads
        .len()
        .checked_mul(std::mem::size_of::<VjValue>())
        .and_then(|size| u32::try_from(size).ok())
        .ok_or_else(|| fail("native record field output exceeds ABI range"))?;
    let descriptors_slot = builder.create_sized_stack_slot(StackSlotData::new(
        StackSlotKind::ExplicitSlot,
        descriptors_size,
        2,
    ));
    let output_slot = builder.create_sized_stack_slot(StackSlotData::new(
        StackSlotKind::ExplicitSlot,
        output_size,
        3,
    ));
    let descriptors = builder.ins().stack_addr(pointer_type, descriptors_slot, 0);
    let output = builder.ins().stack_addr(pointer_type, output_slot, 0);
    for (descriptor_index, descriptor) in reads.iter().enumerate() {
        let descriptor_offset = descriptor_index
            .checked_mul(std::mem::size_of::<NativeStructFieldRead>())
            .and_then(|offset| i32::try_from(offset).ok())
            .ok_or_else(|| fail("native struct descriptor offset exceeds ABI range"))?;
        let descriptor_pointer =
            builder
                .ins()
                .stack_addr(pointer_type, descriptors_slot, descriptor_offset);
        let words = [
            descriptor.owner_output_index,
            descriptor.owner_module_index,
            descriptor.owner_item_index,
            descriptor.owner_type_index,
            descriptor.field_index,
            descriptor.field_type_index,
        ];
        for (word_index, word) in words.into_iter().enumerate() {
            let offset = word_index
                .checked_mul(std::mem::size_of::<u32>())
                .and_then(|offset| i32::try_from(offset).ok())
                .ok_or_else(|| fail("native struct descriptor word offset exceeds ABI range"))?;
            let target = builder
                .ins()
                .iadd_imm_s(descriptor_pointer, i64::from(offset));
            let value = builder.ins().iconst(types::I32, i64::from(word));
            builder
                .ins()
                .store(MemFlagsData::trusted(), value, target, 0);
        }
    }
    let helper = module.declare_func_in_func(struct_fields_id, builder.func);
    let count_value = builder.ins().iconst(types::I64, i64::from(field_count));
    let call = builder.ins().call(
        helper,
        &[native_context, owner, descriptors, count_value, output],
    );
    if builder.inst_results(call).is_empty() {
        return Err(fail("native struct fields helper returned no status"));
    }
    guard_native_status(builder, native_context, error_block);
    for leaf in leaves {
        let output_base = leaf
            .output_index
            .checked_mul(std::mem::size_of::<VjValue>())
            .ok_or_else(|| fail("native struct field output offset overflows"))?;
        if leaf.tagged {
            let tag_offset = output_base
                .checked_add(std::mem::offset_of!(VjValue, tag))
                .and_then(|offset| i32::try_from(offset).ok())
                .ok_or_else(|| fail("native tagged field tag offset exceeds ABI range"))?;
            let auxiliary_offset = output_base
                .checked_add(std::mem::offset_of!(VjValue, auxiliary))
                .and_then(|offset| i32::try_from(offset).ok())
                .ok_or_else(|| fail("native tagged field auxiliary offset exceeds ABI range"))?;
            let tag = builder
                .ins()
                .load(types::I32, MemFlagsData::trusted(), output, tag_offset);
            let auxiliary = builder.ins().load(
                types::I32,
                MemFlagsData::trusted(),
                output,
                auxiliary_offset,
            );
            let tag = builder.ins().uextend(types::I64, tag);
            let auxiliary = builder.ins().uextend(types::I64, auxiliary);
            let auxiliary = builder.ins().ishl_imm_u(auxiliary, 32);
            let header = builder.ins().bor(tag, auxiliary);
            let header_offset = leaf
                .destination_word
                .checked_mul(std::mem::size_of::<u64>())
                .and_then(|offset| i32::try_from(offset).ok())
                .ok_or_else(|| fail("native tagged frame offset exceeds Cranelift range"))?;
            let header_target = builder
                .ins()
                .stack_addr(pointer_type, destination, header_offset);
            builder
                .ins()
                .store(MemFlagsData::trusted(), header, header_target, 0);
        }
        let payload_offset = output_base
            .checked_add(std::mem::offset_of!(VjValue, payload))
            .and_then(|offset| i32::try_from(offset).ok())
            .ok_or_else(|| fail("native struct field output offset exceeds ABI range"))?;
        let payload =
            builder
                .ins()
                .load(types::I64, MemFlagsData::trusted(), output, payload_offset);
        let byte_offset = leaf
            .destination_word
            .checked_add(usize::from(leaf.tagged))
            .and_then(|word| word.checked_mul(std::mem::size_of::<u64>()))
            .and_then(|offset| i32::try_from(offset).ok())
            .ok_or_else(|| fail("native nested frame byte offset exceeds Cranelift range"))?;
        let target = builder
            .ins()
            .stack_addr(pointer_type, destination, byte_offset);
        builder
            .ins()
            .store(MemFlagsData::trusted(), payload, target, 0);
    }
    Ok(())
}

fn lower_native_record_frame_argument(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    source: crate::syntax::Span,
    value: &crate::cfg_ir::CfgValue,
    inline_scalar_records: &HashSet<CfgValueId>,
    value_variables: &[Variable],
    frame_layouts: &crate::native_frame_layout::NativeFrameLayoutRegistry,
    pointer_type: types::Type,
    module: &mut JITModule,
    struct_fields_id: FuncId,
    native_context: cranelift_codegen::ir::Value,
    error_block: cranelift_codegen::ir::Block,
    builder: &mut FunctionBuilder<'_>,
) -> Result<cranelift_codegen::ir::Value, NativeCompileError> {
    let fail =
        |message: &str| NativeCompileError::new(function.module, Some(source), message.into());
    let layout = frame_layouts
        .record(value.ty)
        .ok_or_else(|| fail("typed direct-call record argument has no checked frame layout"))?;
    if !frame_layouts.is_flat_projection_frame_record(value.ty)
        || !native_projection_frame_record_supported(program, layout)
    {
        return Err(fail(
            "typed direct-call record argument requires a supported flat checked layout",
        ));
    }
    let value_payload = use_value(builder, value_variables, value.id, function)
        .map_err(|message| fail(&message))?;
    if inline_scalar_records.contains(&value.id) {
        return Ok(if pointer_type == types::I64 {
            value_payload
        } else {
            builder.ins().ireduce(pointer_type, value_payload)
        });
    }
    let byte_size = layout
        .word_kinds
        .len()
        .checked_mul(std::mem::size_of::<u64>())
        .and_then(|size| u32::try_from(size).ok())
        .filter(|size| *size != 0)
        .ok_or_else(|| fail("typed direct-call frame exceeds the Cranelift stack-slot range"))?;
    let stack_slot = builder.create_sized_stack_slot(StackSlotData::new(
        StackSlotKind::ExplicitSlot,
        byte_size,
        3,
    ));
    lower_native_owner_record_into_frame(
        program,
        function,
        source,
        value.ty,
        value_payload,
        0,
        stack_slot,
        frame_layouts,
        pointer_type,
        module,
        struct_fields_id,
        native_context,
        error_block,
        builder,
    )?;
    Ok(builder.ins().stack_addr(pointer_type, stack_slot, 0))
}

fn spill_native_inline_record(
    program: &TypedCfgProgram<'_>,
    layouts: &crate::native_frame_layout::NativeFrameLayoutRegistry,
    function: &TypedCfgFunction,
    record: &crate::native_frame_layout::NativeRecordFrameLayout,
    spill: &NativeInlineRecordSpill,
    stack_slot: cranelift_codegen::ir::StackSlot,
    native_context: cranelift_codegen::ir::Value,
    pointer_type: types::Type,
    builder: &mut FunctionBuilder<'_>,
) -> Result<(), NativeCompileError> {
    let fail = |message: &str| NativeCompileError::new(function.module, None, message.to_owned());
    let word_types = layouts
        .inline_word_types(record.type_id)
        .ok_or_else(|| fail("inline record has no flattened checked word types"))?;
    if spill.fields.len() != word_types.len() || word_types.len() != record.word_kinds.len() {
        return Err(fail(
            "inline record spill differs from its checked frame layout",
        ));
    }
    for (word, (type_id, field_spill)) in word_types.iter().zip(spill.fields.iter()).enumerate() {
        let expected_tag = native_value_tag(program, *type_id)
            .ok_or_else(|| fail("inline record word has no native ABI tag"))?;
        if field_spill.tag != expected_tag {
            return Err(fail("inline record word differs from its typed spill slot"));
        }
        let offset = word
            .checked_mul(std::mem::size_of::<u64>())
            .and_then(|bytes| i32::try_from(bytes).ok())
            .ok_or_else(|| fail("inline record spill offset exceeds Cranelift range"))?;
        let address = builder.ins().stack_addr(pointer_type, stack_slot, offset);
        let payload = builder
            .ins()
            .load(types::I64, MemFlagsData::trusted(), address, 0);
        let initialized = builder.ins().iconst(types::I8, 1);
        native_frame_spill_store(
            native_context,
            pointer_type,
            field_spill.index,
            payload,
            initialized,
            function,
            builder,
        )?;
    }
    Ok(())
}

fn restore_native_inline_record(
    program: &TypedCfgProgram<'_>,
    layouts: &crate::native_frame_layout::NativeFrameLayoutRegistry,
    function: &TypedCfgFunction,
    record: &crate::native_frame_layout::NativeRecordFrameLayout,
    spill: &NativeInlineRecordSpill,
    stack_slot: cranelift_codegen::ir::StackSlot,
    native_context: cranelift_codegen::ir::Value,
    pointer_type: types::Type,
    error_block: cranelift_codegen::ir::Block,
    builder: &mut FunctionBuilder<'_>,
) -> Result<cranelift_codegen::ir::Value, NativeCompileError> {
    let fail = |message: &str| NativeCompileError::new(function.module, None, message.to_owned());
    let word_types = layouts
        .inline_word_types(record.type_id)
        .ok_or_else(|| fail("inline record has no flattened checked word types"))?;
    if spill.fields.len() != word_types.len() || word_types.len() != record.word_kinds.len() {
        return Err(fail(
            "inline record spill differs from its checked frame layout",
        ));
    }
    for (word, (type_id, field_spill)) in word_types.iter().zip(spill.fields.iter()).enumerate() {
        let expected_tag = native_value_tag(program, *type_id)
            .ok_or_else(|| fail("inline record word has no native ABI tag"))?;
        if field_spill.tag != expected_tag {
            return Err(fail("inline record word differs from its typed spill slot"));
        }
        let initialized = native_frame_spill_is_initialized(
            native_context,
            pointer_type,
            field_spill.index,
            function,
            builder,
        )?;
        let field_restore = builder.create_block();
        builder
            .ins()
            .brif(initialized, field_restore, &[], error_block, &[]);
        builder.switch_to_block(field_restore);
        let payload = native_frame_spill_load(
            native_context,
            pointer_type,
            field_spill.index,
            function,
            builder,
        )?;
        let offset = word
            .checked_mul(std::mem::size_of::<u64>())
            .and_then(|bytes| i32::try_from(bytes).ok())
            .ok_or_else(|| fail("inline record restore offset exceeds Cranelift range"))?;
        let address = builder.ins().stack_addr(pointer_type, stack_slot, offset);
        builder
            .ins()
            .store(MemFlagsData::trusted(), payload, address, 0);
    }
    let address = builder.ins().stack_addr(pointer_type, stack_slot, 0);
    Ok(if pointer_type == types::I64 {
        address
    } else {
        builder.ins().uextend(types::I64, address)
    })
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
    #[cfg(feature = "execution-diagnostics")]
    adapter
        .state
        .set_diagnostic_native_safepoint_source(unsafe {
            native_safepoint_source_start(runtime_context.safepoint_roots)
        });
    #[cfg(feature = "solution-native-baseline")]
    let native_roots_active = if adapter.state.native_safepoint_collection_due(0) {
        let native_roots = match unsafe {
            native_safepoint_values(
                runtime_context.frame,
                arguments,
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
        #[cfg(feature = "execution-diagnostics")]
        adapter
            .state
            .set_diagnostic_native_safepoint_source(unsafe {
                native_safepoint_source_start(runtime_context.safepoint_roots)
            });
        adapter.state.begin_native_safepoint(native_roots);
        true
    } else {
        false
    };
    let outcome = catch_unwind(AssertUnwindSafe(|| {
        #[cfg(feature = "solution-native-baseline")]
        adapter.state.sweep_native_values_if_due()?;
        adapter.call(
            module_index,
            ordinal,
            expected_result_tag,
            expected_result_type_index,
            arguments,
        )
    }));
    #[cfg(feature = "solution-native-baseline")]
    if native_roots_active {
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
    let byte_count = match usize::try_from(byte_count) {
        Ok(count) if count <= MAX_NATIVE_STRING_BYTES => count,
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
    match with_native_helper_roots(
        runtime_context,
        adapter.state,
        &[],
        "panic while interning a native string literal",
        |state| state.intern_native_string(std::sync::Arc::<str>::from(text)),
    ) {
        Ok(handle) => handle.payload as i64,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_string_concat(
    context: *mut NativeRuntimeContext,
    left_payload: i64,
    right_payload: i64,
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
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let arena = adapter.state.native_value_arena_id();
    let left = VjValue {
        tag: VJ_VALUE_HEAP_HANDLE,
        auxiliary: arena,
        payload: left_payload as u64,
    };
    let right = VjValue {
        tag: VJ_VALUE_HEAP_HANDLE,
        auxiliary: arena,
        payload: right_payload as u64,
    };
    match catch_unwind(AssertUnwindSafe(|| {
        with_native_helper_roots(
            runtime_context,
            adapter.state,
            &[left, right],
            "panic while concatenating native strings",
            |state| {
                let left = state.decode_native_heap_value(left)?;
                let right = state.decode_native_heap_value(right)?;
                let (RuntimeValue::String(left), RuntimeValue::String(right)) = (left, right)
                else {
                    return Err(native_abi_error(
                        "native string concatenation received a non-String value",
                    ));
                };
                let capacity = left
                    .len()
                    .checked_add(right.len())
                    .filter(|size| *size <= MAX_NATIVE_STRING_BYTES)
                    .ok_or_else(|| native_abi_error("native concatenated String exceeds limit"))?;
                let mut result = String::with_capacity(capacity);
                result.push_str(&left);
                result.push_str(&right);
                state.intern_native_string(std::sync::Arc::<str>::from(result))
            },
        )
    })) {
        Ok(Ok(value)) => value.payload as i64,
        Ok(Err(error)) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
        Err(_) => {
            adapter.error = Some(native_abi_error("panic in native string concatenation"));
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_integer_division(
    context: *mut NativeRuntimeContext,
    left: i64,
    right: i64,
    remainder: u32,
) -> i64 {
    if context.is_null() {
        return 0;
    }
    // SAFETY: generated code passes the invocation-local context.
    let runtime_context = unsafe { &mut *context };
    if runtime_context.user_data.is_null() || remainder > 1 {
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    if right == 0 {
        adapter.error = Some(RuntimeError::global(RuntimeErrorKind::DivisionByZero));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    if remainder == 0 {
        left.wrapping_div(right)
    } else {
        left.wrapping_rem(right)
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_optional_int_unwrap(
    context: *mut NativeRuntimeContext,
    optional_payload: i64,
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
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let handle = VjValue {
        tag: VJ_VALUE_HEAP_HANDLE,
        auxiliary: adapter.state.native_value_arena_id(),
        payload: optional_payload as u64,
    };
    let result = if optional_payload == 0 {
        Err(RuntimeError::global(RuntimeErrorKind::InvalidOperand))
    } else {
        with_native_helper_roots(
            runtime_context,
            adapter.state,
            &[handle],
            "panic while unwrapping native Optional<Int>",
            |state| match state.decode_native_heap_value(handle)? {
                RuntimeValue::Integer(value) => Ok(value),
                _ => Err(native_abi_error(
                    "native Optional<Int> contains a non-Int heap value",
                )),
            },
        )
    };
    match result {
        Ok(value) => value,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_optional_int_wrap(
    context: *mut NativeRuntimeContext,
    value: i64,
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
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    match with_native_helper_roots(
        runtime_context,
        adapter.state,
        &[],
        "panic while wrapping a native Optional<Int>",
        |state| state.insert_native_optional_int(value),
    ) {
        Ok(handle) => handle.payload as i64,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_string_compare(
    context: *mut NativeRuntimeContext,
    left_payload: i64,
    right_payload: i64,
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
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let arena = adapter.state.native_value_arena_id();
    let left = VjValue {
        tag: VJ_VALUE_HEAP_HANDLE,
        auxiliary: arena,
        payload: left_payload as u64,
    };
    let right = VjValue {
        tag: VJ_VALUE_HEAP_HANDLE,
        auxiliary: arena,
        payload: right_payload as u64,
    };
    match with_native_helper_roots(
        runtime_context,
        adapter.state,
        &[left, right],
        "panic while comparing native strings",
        |state| {
            let left = state.decode_native_heap_value(left)?;
            let right = state.decode_native_heap_value(right)?;
            let (RuntimeValue::String(left), RuntimeValue::String(right)) = (left, right) else {
                return Err(native_abi_error(
                    "native String comparison received a non-String value",
                ));
            };
            Ok(match left.cmp(&right) {
                std::cmp::Ordering::Less => -1,
                std::cmp::Ordering::Equal => 0,
                std::cmp::Ordering::Greater => 1,
            })
        },
    ) {
        Ok(value) => value,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_int_array_literal(
    context: *mut NativeRuntimeContext,
    values: *const VjValue,
    value_count: u64,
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
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let value_count = match usize::try_from(value_count) {
        Ok(count) if count <= crate::native_values::MAX_NATIVE_INT_ARRAY_LENGTH => count,
        _ => {
            adapter.error = Some(native_abi_error("native Int array length is invalid"));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
    };
    if value_count > 0 && values.is_null() {
        adapter.error = Some(native_abi_error("native Int array value pointer is null"));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    // SAFETY: the generated caller owns exactly `value_count` VjValue records
    // in a stack slot that remains live through this helper call.
    let values = if value_count == 0 {
        &[][..]
    } else {
        unsafe { std::slice::from_raw_parts(values, value_count) }
    };
    let mut integers = Vec::with_capacity(value_count);
    for value in values {
        let Some(integer) = value.as_integer() else {
            adapter.error = Some(native_abi_error("native Int array element is malformed"));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        };
        integers.push(integer);
    }
    match with_native_helper_roots(
        runtime_context,
        adapter.state,
        values,
        "panic while creating a native Int array",
        |state| state.create_native_int_array(integers),
    ) {
        Ok(handle) => handle.payload as i64,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_string_array_literal(
    context: *mut NativeRuntimeContext,
    array_type_index: u32,
    elements: *const VjValue,
    element_count: u64,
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
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let Some(array_type) = adapter.program.types().type_id_at_index(array_type_index) else {
        adapter.error = Some(native_abi_error(
            "native String-array type identity is invalid",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    if !adapter
        .state
        .native_array_kinds(array_type)
        .is_some_and(|kinds| kinds.string)
    {
        adapter.error = Some(native_abi_error(
            "native String-array literal has a non-[String] checked type",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    let element_count = match usize::try_from(element_count) {
        Ok(count) if count <= crate::native_values::MAX_NATIVE_INT_ARRAY_LENGTH => count,
        _ => {
            adapter.error = Some(native_abi_error("native String-array length is invalid"));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
    };
    if element_count > 0 && elements.is_null() {
        adapter.error = Some(native_abi_error(
            "native String-array element pointer is null",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    // SAFETY: generated code owns `element_count` VjValue records through this
    // helper call.
    let elements = if element_count == 0 {
        &[][..]
    } else {
        unsafe { std::slice::from_raw_parts(elements, element_count) }
    };
    if elements
        .iter()
        .any(|value| value.tag != VJ_VALUE_HEAP_HANDLE || value.auxiliary != 0)
    {
        adapter.error = Some(native_abi_error(
            "native String-array elements must be payload-only heap handles",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    match with_native_helper_roots(
        runtime_context,
        adapter.state,
        elements,
        "panic while creating a native String array",
        |state| {
            let mut values = Vec::with_capacity(element_count);
            for element in elements {
                match state.decode_native_heap_value(*element)? {
                    RuntimeValue::String(value) => values.push(RuntimeValue::String(value)),
                    _ => {
                        return Err(native_abi_error(
                            "native String-array element uses a non-String heap value",
                        ));
                    }
                }
            }
            state.create_native_array(values)
        },
    ) {
        Ok(handle) => handle.payload as i64,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_int_array_index(
    context: *mut NativeRuntimeContext,
    array_payload: i64,
    index: i64,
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
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let handle = VjValue {
        tag: VJ_VALUE_HEAP_HANDLE,
        auxiliary: 0,
        payload: array_payload as u64,
    };
    match catch_unwind(AssertUnwindSafe(|| {
        adapter.state.native_int_array_index(handle, index)
    })) {
        Ok(Ok(value)) => value,
        Ok(Err(error)) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
        Err(_) => {
            adapter.error = Some(native_abi_error("panic while indexing a native Int array"));
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_string_array_index(
    context: *mut NativeRuntimeContext,
    array_payload: i64,
    index: i64,
    array_type_index: u32,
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
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let Some(array_type) = adapter.program.types().type_id_at_index(array_type_index) else {
        adapter.error = Some(native_abi_error(
            "native String-array type identity is invalid",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    if !adapter
        .state
        .native_array_kinds(array_type)
        .is_some_and(|kinds| kinds.string)
    {
        adapter.error = Some(native_abi_error(
            "native String-array index has a non-[String] checked type",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    let handle = VjValue {
        tag: VJ_VALUE_HEAP_HANDLE,
        auxiliary: 0,
        payload: array_payload as u64,
    };
    match with_native_helper_roots(
        runtime_context,
        adapter.state,
        &[handle],
        "panic while indexing a native String array",
        |state| state.native_string_array_index(handle, index),
    ) {
        Ok(value) => value.payload as i64,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_array_length(
    context: *mut NativeRuntimeContext,
    array_payload: i64,
    array_type_index: u32,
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
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let Some(array_type) = adapter.program.types().type_id_at_index(array_type_index) else {
        adapter.error = Some(native_abi_error(
            "native array-length type identity is invalid",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    if adapter.state.native_array_kinds(array_type).is_none() {
        adapter.error = Some(native_abi_error(
            "native array length requires a supported checked array type",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    let handle = VjValue {
        tag: VJ_VALUE_HEAP_HANDLE,
        auxiliary: 0,
        payload: array_payload as u64,
    };
    match with_native_helper_roots(
        runtime_context,
        adapter.state,
        &[handle],
        "panic while reading a native array length",
        |state| {
            let length = state.native_array_length(handle)?;
            i64::try_from(length).map_err(|_| native_abi_error("native array length exceeds ABI"))
        },
    ) {
        Ok(value) => value,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_value_array_literal(
    context: *mut NativeRuntimeContext,
    array_type_index: u32,
    elements: *const VjValue,
    element_count: u64,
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
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let Some(array_type) = adapter.program.types().type_id_at_index(array_type_index) else {
        adapter.error = Some(native_abi_error(
            "native value-array type identity is invalid",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    let Ok(TypeKind::Array(element_type)) = adapter.program.types().get(array_type) else {
        adapter.error = Some(native_abi_error(
            "native value-array result is not an array",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    let element_count = match usize::try_from(element_count) {
        Ok(count) if count <= crate::native_values::MAX_NATIVE_INT_ARRAY_LENGTH => count,
        _ => {
            adapter.error = Some(RuntimeError::global(RuntimeErrorKind::HeapHandleExhausted));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
    };
    if !adapter
        .state
        .native_array_kinds(array_type)
        .is_some_and(|kinds| kinds.generic)
        || (element_count > 0 && elements.is_null())
    {
        adapter.error = Some(native_abi_error(
            "native value-array type or storage is invalid",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    // SAFETY: generated code provides exactly `element_count` descriptors in
    // the stack buffer for this helper call; the empty case uses no buffer.
    let descriptors = if element_count == 0 {
        &[][..]
    } else {
        unsafe { std::slice::from_raw_parts(elements, element_count) }
    };
    let expected_tag = adapter.state.native_type_tag(*element_type);
    if expected_tag.is_none_or(|tag| descriptors.iter().any(|value| value.tag != tag)) {
        adapter.error = Some(native_abi_error(
            "native value-array element tag does not match its checked element type",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    let roots = descriptors
        .iter()
        .copied()
        .filter_map(|value| {
            if value.tag == VJ_VALUE_HEAP_HANDLE || value.tag == VJ_VALUE_TASK_HANDLE {
                Some(value)
            } else {
                value.as_native_closure_handle(adapter.state.native_value_arena_id())
            }
        })
        .collect::<Vec<_>>();
    match catch_unwind(AssertUnwindSafe(|| {
        with_native_helper_roots(
            runtime_context,
            adapter.state,
            &roots,
            "panic while creating a native value array",
            |state| {
                let mut values = Vec::with_capacity(element_count);
                for descriptor in descriptors {
                    let value = decode_native_typed_value(
                        *descriptor,
                        *element_type,
                        state,
                        adapter.program,
                    )?;
                    if !state.native_value_matches_type(
                        &value,
                        *element_type,
                        adapter.program.types(),
                    ) {
                        return Err(native_abi_error(
                            "native value-array element does not match its checked type",
                        ));
                    }
                    values.push(*descriptor);
                }
                state.create_native_value_array(*element_type, values)
            },
        )
    })) {
        Ok(Ok(handle)) => handle.payload as i64,
        Ok(Err(error)) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
        Err(_) => {
            adapter.error = Some(native_abi_error(
                "panic while creating a native value array",
            ));
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_value_array_index(
    context: *mut NativeRuntimeContext,
    array_payload: i64,
    index: i64,
    array_type_index: u32,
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
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let Some(array_type) = adapter.program.types().type_id_at_index(array_type_index) else {
        adapter.error = Some(native_abi_error("native value-array index type is invalid"));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    let Ok(TypeKind::Array(element_type)) = adapter.program.types().get(array_type) else {
        adapter.error = Some(native_abi_error(
            "native value-array index target is not an array",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    if !adapter
        .state
        .native_array_kinds(array_type)
        .is_some_and(|kinds| kinds.generic)
    {
        adapter.error = Some(native_abi_error(
            "native value-array index type is unsupported",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    let handle = VjValue {
        tag: VJ_VALUE_HEAP_HANDLE,
        auxiliary: 0,
        payload: array_payload as u64,
    };
    match catch_unwind(AssertUnwindSafe(|| {
        with_native_helper_roots(
            runtime_context,
            adapter.state,
            &[handle],
            "panic while indexing a native value array",
            |state| {
                if let Some(value) =
                    state.native_value_array_element_if_typed(handle, index, *element_type)?
                {
                    return Ok(value);
                }
                let value = state.native_array_element(handle, index)?;
                if !state.native_value_matches_type(&value, *element_type, adapter.program.types())
                {
                    return Err(native_abi_error(
                        "native value-array element does not match its checked type",
                    ));
                }
                encode_native_typed_value(value, *element_type, state, adapter.program)
            },
        )
    })) {
        Ok(Ok(value)) => value.payload as i64,
        Ok(Err(error)) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
        Err(_) => {
            adapter.error = Some(native_abi_error(
                "panic while indexing a native value array",
            ));
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_array_append(
    context: *mut NativeRuntimeContext,
    array_payload: i64,
    array_type_index: u32,
    value_tag: u32,
    value_payload: i64,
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
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let Some(array_type) = adapter.program.types().type_id_at_index(array_type_index) else {
        adapter.error = Some(native_abi_error("native appended array type is invalid"));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    let Ok(TypeKind::Array(element_type)) = adapter.program.types().get(array_type) else {
        adapter.error = Some(native_abi_error("native append target is not an array"));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    if adapter.state.native_type_tag(array_type) != Some(VJ_VALUE_HEAP_HANDLE)
        || adapter.state.native_type_tag(*element_type) != Some(value_tag)
        || !matches!(
            value_tag,
            VJ_VALUE_INT | VJ_VALUE_BOOL | VJ_VALUE_FLOAT64 | VJ_VALUE_HEAP_HANDLE
        )
    {
        adapter.error = Some(native_abi_error(
            "native append target or element does not match a supported checked array type",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    let value_arena_id = adapter.state.native_value_arena_id();
    let array_handle = VjValue {
        tag: VJ_VALUE_HEAP_HANDLE,
        auxiliary: value_arena_id,
        payload: array_payload as u64,
    };
    let value = VjValue {
        tag: value_tag,
        auxiliary: if value_tag == VJ_VALUE_HEAP_HANDLE {
            value_arena_id
        } else {
            0
        },
        payload: value_payload as u64,
    };
    let mut roots = vec![array_handle];
    if value.tag == VJ_VALUE_HEAP_HANDLE {
        roots.push(value);
    }
    let outcome = catch_unwind(AssertUnwindSafe(|| {
        with_native_helper_roots(
            runtime_context,
            adapter.state,
            &roots,
            "panic while appending to a native array",
            |state| {
                let decoded =
                    decode_native_typed_value(value, *element_type, state, adapter.program)?;
                if !state.native_value_matches_prevalidated_type(
                    &decoded,
                    *element_type,
                    adapter.program,
                ) {
                    return Err(native_abi_error(
                        "native appended value does not match its checked element type",
                    ));
                }
                match state.append_native_value_array_element(array_handle, *element_type, value)? {
                    Some(updated) => Ok(updated),
                    None => state.append_native_array_value(array_handle, decoded),
                }
            },
        )
    }));
    match outcome {
        Ok(Ok(updated)) => updated.payload as i64,
        Ok(Err(error)) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
        Err(_) => {
            adapter.error = Some(native_abi_error("panic in native array append helper"));
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_array_set(
    context: *mut NativeRuntimeContext,
    array_payload: i64,
    index: i64,
    array_type_index: u32,
    value_tag: u32,
    value_payload: i64,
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
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let Some(array_type) = adapter.program.types().type_id_at_index(array_type_index) else {
        adapter.error = Some(native_abi_error("native assigned array type is invalid"));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    let Ok(TypeKind::Array(element_type)) = adapter.program.types().get(array_type) else {
        adapter.error = Some(native_abi_error("native assignment target is not an array"));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    if adapter.state.native_array_kinds(array_type).is_none()
        || adapter.state.native_type_tag(*element_type) != Some(value_tag)
    {
        adapter.error = Some(native_abi_error(
            "native assignment target or element does not match a supported checked array type",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    let value_arena_id = adapter.state.native_value_arena_id();
    let array_handle = VjValue {
        tag: VJ_VALUE_HEAP_HANDLE,
        auxiliary: value_arena_id,
        payload: array_payload as u64,
    };
    let value = VjValue {
        tag: value_tag,
        auxiliary: if value_tag == VJ_VALUE_HEAP_HANDLE {
            value_arena_id
        } else {
            0
        },
        payload: value_payload as u64,
    };
    let mut roots = [array_handle; 2];
    let root_count = if value.tag == VJ_VALUE_HEAP_HANDLE {
        roots[1] = value;
        2
    } else {
        1
    };
    let outcome = catch_unwind(AssertUnwindSafe(|| {
        with_native_helper_roots(
            runtime_context,
            adapter.state,
            &roots[..root_count],
            "panic while assigning a native array element",
            |state| {
                let decoded =
                    decode_native_typed_value(value, *element_type, state, adapter.program)?;
                if !native_runtime_value_matches_field_type(
                    state,
                    adapter.program,
                    &decoded,
                    *element_type,
                ) {
                    return Err(native_abi_error(
                        "native assigned value does not match its checked element type",
                    ));
                }
                match state.set_native_value_array_element(
                    array_handle,
                    index,
                    *element_type,
                    value,
                )? {
                    Some(updated) => Ok(updated),
                    None => state.set_native_array_element(array_handle, index, decoded),
                }
            },
        )
    }));
    match outcome {
        Ok(Ok(updated)) => updated.payload as i64,
        Ok(Err(error)) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
        Err(_) => {
            adapter.error = Some(native_abi_error("panic in native array assignment helper"));
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
fn with_native_helper_roots<T>(
    runtime_context: &mut NativeRuntimeContext,
    state: &mut ExecutionState<'_>,
    arguments: &[VjValue],
    panic_message: &'static str,
    operation: impl FnOnce(&mut ExecutionState<'_>) -> Result<T, RuntimeError>,
) -> Result<T, RuntimeError> {
    with_native_helper_roots_with_heap_allocation(
        runtime_context,
        state,
        arguments,
        0,
        panic_message,
        operation,
    )
}

#[cfg(feature = "solution-native-baseline")]
fn with_native_helper_roots_with_heap_allocation<T>(
    runtime_context: &mut NativeRuntimeContext,
    state: &mut ExecutionState<'_>,
    arguments: &[VjValue],
    pending_heap_allocations: usize,
    panic_message: &'static str,
    operation: impl FnOnce(&mut ExecutionState<'_>) -> Result<T, RuntimeError>,
) -> Result<T, RuntimeError> {
    #[cfg(feature = "execution-diagnostics")]
    state.set_diagnostic_native_safepoint_source(unsafe {
        native_safepoint_source_start(runtime_context.safepoint_roots)
    });
    let roots_active = state.native_safepoint_collection_due(pending_heap_allocations);
    if roots_active {
        let roots = unsafe {
            native_safepoint_values(
                runtime_context.frame,
                arguments,
                runtime_context.safepoint_roots,
                state.native_value_arena_id(),
                state.native_task_arena_id(),
            )
        }?;
        #[cfg(feature = "execution-diagnostics")]
        state.set_diagnostic_native_safepoint_source(unsafe {
            native_safepoint_source_start(runtime_context.safepoint_roots)
        });
        state.begin_native_safepoint(roots);
    }
    #[cfg(feature = "execution-diagnostics")]
    let sample_helper_time = state.begin_native_runtime_helper_sample(panic_message);
    #[cfg(feature = "execution-diagnostics")]
    let helper_started = sample_helper_time.then(std::time::Instant::now);
    let outcome = catch_unwind(AssertUnwindSafe(|| {
        let collected =
            state.maybe_collect_runtime_at_native_safepoint(pending_heap_allocations)?;
        if !collected {
            state.sweep_native_values_if_due()?;
        }
        operation(state)
    }));
    #[cfg(feature = "execution-diagnostics")]
    if let Ok(Err(error)) = &outcome {
        eprintln!(
            "[VJ_NATIVE_HELPER_FAILURE] helper={panic_message:?} arena={} error={error:?}",
            state.native_value_arena_id(),
        );
    }
    #[cfg(feature = "execution-diagnostics")]
    if let Some(helper_started) = helper_started {
        state.record_native_runtime_helper_sample(
            panic_message,
            helper_started.elapsed().as_nanos(),
        );
    }
    if roots_active {
        state.end_native_safepoint()?;
    }
    match outcome {
        Ok(result) => result,
        Err(_) => Err(native_abi_error(panic_message)),
    }
}

#[cfg(feature = "solution-native-baseline")]
fn native_struct_declaration(
    program: &TypedCfgProgram<'_>,
    type_index: u32,
    module_index: u32,
    item_index: u32,
) -> Result<DeclarationId, RuntimeError> {
    let type_id = native_struct_type_identity(program, type_index, module_index, item_index)?;
    match program.types().get(type_id) {
        Ok(TypeKind::Nominal { declaration, .. }) => Ok(*declaration),
        _ => Err(native_abi_error(
            "native Int struct type identity is invalid",
        )),
    }
}

#[cfg(feature = "solution-native-baseline")]
fn native_struct_type_identity(
    program: &TypedCfgProgram<'_>,
    type_index: u32,
    module_index: u32,
    item_index: u32,
) -> Result<crate::types::TypeId, RuntimeError> {
    let Some(type_id) = program.types().type_id_at_index(type_index) else {
        return Err(native_abi_error(
            "native Int struct type identity is invalid",
        ));
    };
    let expected_module = usize::try_from(module_index)
        .map_err(|_| native_abi_error("native Int struct module index is invalid"))?;
    let expected_item = usize::try_from(item_index)
        .map_err(|_| native_abi_error("native Int struct item index is invalid"))?;
    match program.types().get(type_id) {
        Ok(TypeKind::Nominal { declaration, .. })
            if declaration.module.index() == expected_module
                && declaration.item_index == expected_item =>
        {
            Ok(type_id)
        }
        _ => Err(native_abi_error(
            "native Int struct declaration does not match its checked type",
        )),
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_struct_literal(
    context: *mut NativeRuntimeContext,
    module_index: u32,
    item_index: u32,
    type_index: u32,
    fields: *const NativeStructField,
    field_count: u64,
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
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let type_id =
        match native_struct_type_identity(adapter.program, type_index, module_index, item_index) {
            Ok(type_id) => type_id,
            Err(error) => {
                adapter.error = Some(error);
                runtime_context.status = VjStatus::FAILED.0;
                return 0;
            }
        };
    let field_count = match usize::try_from(field_count) {
        Ok(count) if count <= crate::native_values::MAX_NATIVE_STRUCT_FIELDS => count,
        _ => {
            adapter.error = Some(native_abi_error("native struct field count is invalid"));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
    };
    if field_count > 0 && fields.is_null() {
        adapter.error = Some(native_abi_error("native Int struct field pointer is null"));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    // SAFETY: generated code owns exactly `field_count` descriptors in a stack
    // slot that remains live through this helper call.
    let fields = if field_count == 0 {
        &[][..]
    } else {
        unsafe { std::slice::from_raw_parts(fields, field_count) }
    };
    let program = adapter.program;
    let value_arena_id = adapter.state.native_value_arena_id();
    let mut native_fields = Vec::with_capacity(field_count);
    let mut input_handles = Vec::with_capacity(field_count);
    for (field_index, field) in fields.iter().enumerate() {
        let Some(field_type) = program.types().type_id_at_index(field.value_type_index) else {
            adapter.error = Some(native_abi_error(
                "native struct field type index is invalid",
            ));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        };
        let field_value = VjValue {
            tag: field.value_tag,
            auxiliary: field.value_auxiliary,
            payload: field.value_payload,
        };
        if !native_abi_value_matches_field_type(adapter.state, program, field_value, field_type) {
            let actual_kind = if field_value.tag == VJ_VALUE_HEAP_HANDLE {
                match adapter.state.decode_native_heap_value(field_value) {
                    Ok(RuntimeValue::String(_)) => "string",
                    Ok(RuntimeValue::Bytes(_)) => "bytes",
                    Ok(RuntimeValue::Array(_)) => "array",
                    Ok(RuntimeValue::Struct { .. }) => "struct",
                    Ok(RuntimeValue::HttpRouteIndex(_)) => "HTTP route index",
                    Ok(RuntimeValue::Enum { .. }) => "enum",
                    Ok(RuntimeValue::Closure(_)) => "closure",
                    Ok(RuntimeValue::Integer(_)) => "integer",
                    Ok(RuntimeValue::Float(_)) => "float",
                    Ok(RuntimeValue::Boolean(_)) => "boolean",
                    Ok(RuntimeValue::Null) => "null",
                    Ok(RuntimeValue::Function(_)) => "function",
                    Ok(RuntimeValue::Task(_)) => "task",
                    Ok(RuntimeValue::Object(_)) => "object",
                    Ok(RuntimeValue::EnumConstructor { .. }) => "enum constructor",
                    Ok(RuntimeValue::Cell(_)) => "cell",
                    Ok(RuntimeValue::HostCallable(_)) => "host callable",
                    Err(_) => "invalid or stale heap handle",
                }
            } else {
                "non-heap ABI value"
            };
            adapter.error = Some(native_abi_error(&format!(
                "native struct field {field_index} (checked type {:?}, ABI tag {}, auxiliary {}, actual value kind {actual_kind}) does not match its checked type",
                program.types().get(field_type),
                field_value.tag,
                field_value.auxiliary,
            )));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
        let name_length = usize::try_from(field.name_length)
            .ok()
            .filter(|length| *length > 0 && *length <= MAX_NATIVE_STRUCT_FIELD_NAME_BYTES)
            .ok_or_else(|| native_abi_error("native struct field name length is invalid"));
        let name_length = match name_length {
            Ok(length) => length,
            Err(error) => {
                adapter.error = Some(error);
                runtime_context.status = VjStatus::FAILED.0;
                return 0;
            }
        };
        if field.name.is_null() {
            adapter.error = Some(native_abi_error(
                "native struct field descriptor is invalid",
            ));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
        // SAFETY: the descriptor points to a generated stack slot that
        // remains live through this helper call.
        let name_bytes = unsafe { std::slice::from_raw_parts(field.name, name_length) };
        let name = match std::str::from_utf8(name_bytes) {
            Ok(name) => name,
            Err(_) => {
                adapter.error = Some(native_abi_error("native struct field name is not UTF-8"));
                runtime_context.status = VjStatus::FAILED.0;
                return 0;
            }
        };
        native_fields.push(crate::native_values::NativeStructField {
            name: name.to_owned(),
            ty: field_type,
            value: field_value,
        });
        if field_value.tag == VJ_VALUE_HEAP_HANDLE {
            input_handles.push(field_value);
        } else if let Some(handle) = field_value.as_native_closure_handle(value_arena_id) {
            input_handles.push(handle);
        }
    }
    match with_native_helper_roots(
        runtime_context,
        adapter.state,
        &input_handles,
        "panic while creating a native nominal struct",
        |state| state.create_native_struct_from_abi(type_id, native_fields),
    ) {
        Ok(handle) => handle.payload as i64,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_closure_create(
    context: *mut NativeRuntimeContext,
    module_index: u32,
    span_start: u32,
    span_end: u32,
    captures: *const NativeStructField,
    capture_count: u64,
    function_type_index: u32,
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
    // SAFETY: user_data points to the adapter paired with this context.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let capture_count = match usize::try_from(capture_count) {
        Ok(count) if count <= crate::native_values::MAX_NATIVE_STRUCT_FIELDS => count,
        _ => {
            adapter.error = Some(native_abi_error("native closure capture count is invalid"));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
    };
    if capture_count > 0 && captures.is_null() {
        adapter.error = Some(native_abi_error(
            "native closure capture descriptor pointer is null",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    // SAFETY: generated code owns exactly capture_count descriptors through
    // this helper call.
    let captures = if capture_count == 0 {
        &[][..]
    } else {
        unsafe { std::slice::from_raw_parts(captures, capture_count) }
    };
    let code = ClosureCodeId {
        module: ModuleId::from_index(module_index),
        span: crate::syntax::Span {
            start: span_start as usize,
            end: span_end as usize,
        },
    };
    let declaration = synthetic_closure_declaration(code);
    let Some(function) =
        declaration.and_then(|declaration| find_declaration(adapter.program, declaration))
    else {
        adapter.error = Some(native_abi_error(
            "native closure code identity is not present in the checked program",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    let Some(function_type) = adapter
        .program
        .types()
        .type_id_at_index(function_type_index)
    else {
        adapter.error = Some(native_abi_error(
            "native closure function type identity is invalid",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    if function.closure_code != Some(code)
        || function.captures.len() != capture_count
        || !native_closure_signature_matches(adapter.program, function_type, function)
    {
        adapter.error = Some(native_abi_error(
            "native closure code does not match its checked signature or captures",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    let mut handles = Vec::new();
    for (field, capture) in captures.iter().zip(&function.captures) {
        let valid_tag = match capture.mode {
            crate::typed_hir::CaptureMode::Value => adapter
                .state
                .native_value_tag_matches_type(capture.ty, field.value_tag),
            crate::typed_hir::CaptureMode::SharedCell => field.value_tag == VJ_VALUE_HEAP_HANDLE,
        };
        if field.value_type_index != capture.ty.index() || !valid_tag || field.value_auxiliary != 0
        {
            adapter.error = Some(native_abi_error(
                "native closure capture does not match its checked capture type or mode",
            ));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
        let field_value = VjValue {
            tag: field.value_tag,
            auxiliary: field.value_auxiliary,
            payload: field.value_payload,
        };
        if field_value.tag == VJ_VALUE_TASK_HANDLE {
            let mut task_value = field_value;
            if task_value.auxiliary == 0 {
                task_value.auxiliary = adapter.state.native_task_arena_id();
            }
            handles.push(task_value);
        } else if field_value.tag == VJ_VALUE_HEAP_HANDLE {
            handles.push(field_value);
        } else if let Some(closure) =
            field_value.as_native_closure_handle(adapter.state.native_value_arena_id())
        {
            handles.push(closure);
        }
    }
    match with_native_helper_roots_with_heap_allocation(
        runtime_context,
        adapter.state,
        &handles,
        1,
        "panic while creating a native callback closure",
        |state| {
            let values = captures
                .iter()
                .map(|field| VjValue {
                    tag: field.value_tag,
                    auxiliary: field.value_auxiliary,
                    payload: field.value_payload,
                })
                .collect::<Vec<_>>();
            state.create_native_closure(
                adapter.program.types(),
                code,
                values,
                code.module,
                code.span,
            )
        },
    ) {
        Ok(handle) => VjValue::native_closure_reference(handle)
            .map(|value| value.payload as i64)
            .unwrap_or_else(|| {
                adapter.error = Some(native_abi_error(
                    "native closure handle cannot be represented as a callable identity",
                ));
                runtime_context.status = VjStatus::FAILED.0;
                0
            }),
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_closure_captures(
    context: *mut NativeRuntimeContext,
    closure_payload: i64,
    module_index: u32,
    span_start: u32,
    span_end: u32,
    output_payloads: *mut u64,
    output_count: u32,
) -> i32 {
    if context.is_null() {
        return 1;
    }
    // SAFETY: generated code passes the invocation-local context.
    let runtime_context = unsafe { &mut *context };
    if runtime_context.user_data.is_null() {
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    }
    // SAFETY: user_data points to the adapter paired with this context.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let code = ClosureCodeId {
        module: ModuleId::from_index(module_index),
        span: crate::syntax::Span {
            start: span_start as usize,
            end: span_end as usize,
        },
    };
    let output_count = output_count as usize;
    if output_count == 0 || output_count > 1024 || output_payloads.is_null() {
        adapter.error = Some(native_abi_error(
            "native closure capture output range is invalid",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    }
    let Some(declaration) = synthetic_closure_declaration(code) else {
        adapter.error = Some(native_abi_error(
            "native closure capture identity exceeds function-ID range",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    };
    let Some(function) = find_declaration(adapter.program, declaration) else {
        adapter.error = Some(native_abi_error(
            "native closure capture target is not present in the checked program",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    };
    if function.closure_code != Some(code) || function.captures.len() != output_count {
        adapter.error = Some(native_abi_error(
            "native closure capture count or code identity differs from its checked target",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    }
    let closure = VjValue {
        tag: VJ_VALUE_FUNCTION_ID,
        auxiliary: 0,
        payload: closure_payload as u64,
    }
    .as_native_closure_handle(adapter.state.native_value_arena_id());
    let Some(closure) = closure else {
        adapter.error = Some(native_abi_error(
            "native dynamic callable is not an encoded closure reference",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    };
    match with_native_helper_roots(
        runtime_context,
        adapter.state,
        &[closure],
        "panic while reading a native closure capture",
        |state| state.native_closure_captures(closure, code, adapter.program),
    ) {
        Ok(values) => {
            if values.len() != output_count {
                adapter.error = Some(native_abi_error(
                    "native closure capture batch differs from its checked output shape",
                ));
                runtime_context.status = VjStatus::FAILED.0;
                return 1;
            }
            // SAFETY: generated code supplies a stack slot sized from the same
            // checked capture list and keeps it live through this helper call.
            unsafe {
                let output = std::slice::from_raw_parts_mut(output_payloads, output_count);
                for (destination, value) in output.iter_mut().zip(values.iter()) {
                    *destination = value.payload;
                }
            }
            0
        }
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            1
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
const _: NativeClosureCaptures = native_closure_captures;

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_closure_target(
    context: *mut NativeRuntimeContext,
    callable_payload: i64,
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
    // SAFETY: user_data points to the adapter paired with this context.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let callable = VjValue {
        tag: VJ_VALUE_FUNCTION_ID,
        auxiliary: 0,
        payload: callable_payload as u64,
    };
    if callable.as_function_id().is_some() {
        return callable_payload;
    }
    let Some(closure) = callable.as_native_closure_handle(adapter.state.native_value_arena_id())
    else {
        adapter.error = Some(native_abi_error(
            "native dynamic callable identity is malformed",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    let code = match with_native_helper_roots(
        runtime_context,
        adapter.state,
        &[closure],
        "panic while resolving a native closure target",
        |state| state.native_closure_target(closure),
    ) {
        Ok(code) => code,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
    };
    let Some(declaration) = synthetic_closure_declaration(code) else {
        adapter.error = Some(native_abi_error(
            "native dynamic closure identity exceeds function-ID range",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    if !find_declaration(adapter.program, declaration)
        .is_some_and(|function| function.closure_code == Some(code))
    {
        adapter.error = Some(native_abi_error(
            "native dynamic closure identity is not present in the checked program",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    let (Ok(module_index), Ok(declaration_index)) = (
        u32::try_from(declaration.module.index()),
        u32::try_from(declaration.item_index),
    ) else {
        adapter.error = Some(native_abi_error(
            "native closure identity exceeds function-ID range",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    VjValue::function_id(module_index, declaration_index).payload as i64
}

#[cfg(feature = "solution-native-baseline")]
const _: NativeClosureTarget = native_closure_target;

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_cell_create(
    context: *mut NativeRuntimeContext,
    type_index: u32,
    value_tag: u32,
    value_payload: i64,
) -> i64 {
    if context.is_null() {
        return 0;
    }
    // SAFETY: generated code passes the live invocation context.
    let runtime_context = unsafe { &mut *context };
    if runtime_context.user_data.is_null() {
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let Some(ty) = adapter.program.types().type_id_at_index(type_index) else {
        adapter.error = Some(native_abi_error(
            "native shared-cell type identity is invalid",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    if !adapter.state.native_value_tag_matches_type(ty, value_tag) {
        adapter.error = Some(native_abi_error(
            "native shared-cell initializer has the wrong ABI type",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    let value = VjValue {
        tag: value_tag,
        auxiliary: 0,
        payload: value_payload as u64,
    };
    match with_native_helper_roots_with_heap_allocation(
        runtime_context,
        adapter.state,
        &[value],
        1,
        "panic while creating a native shared cell",
        |state| {
            let value = decode_native_typed_value(value, ty, state, adapter.program)?;
            let handle = state.create_native_cell(value)?;
            Ok(handle)
        },
    ) {
        Ok(handle) => handle.payload as i64,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_cell_load(
    context: *mut NativeRuntimeContext,
    cell_payload: i64,
    type_index: u32,
) -> i64 {
    if context.is_null() {
        return 0;
    }
    // SAFETY: generated code passes the live invocation context.
    let runtime_context = unsafe { &mut *context };
    if runtime_context.user_data.is_null() {
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let Some(ty) = adapter.program.types().type_id_at_index(type_index) else {
        adapter.error = Some(native_abi_error(
            "native shared-cell type identity is invalid",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    let cell = VjValue {
        tag: VJ_VALUE_HEAP_HANDLE,
        auxiliary: 0,
        payload: cell_payload as u64,
    };
    match with_native_helper_roots(
        runtime_context,
        adapter.state,
        &[cell],
        "panic while loading a native shared cell",
        |state| {
            let value = state.load_native_cell(cell, ty, adapter.program.types())?;
            encode_native_resume_value(state, value, ty, adapter.program)
        },
    ) {
        Ok(value) => value.payload as i64,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_global_load(
    context: *mut NativeRuntimeContext,
    module_index: u32,
    item_index: u32,
    type_index: u32,
) -> i64 {
    if context.is_null() {
        return 0;
    }
    // SAFETY: generated code passes the live invocation context.
    let runtime_context = unsafe { &mut *context };
    if runtime_context.user_data.is_null() {
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let result = (|| {
        let declaration = adapter
            .program
            .modules
            .iter()
            .flat_map(|module| &module.globals)
            .find(|global| {
                global.declaration.module.index() == module_index as usize
                    && global.declaration.item_index == item_index as usize
            })
            .map(|global| global.declaration)
            .ok_or_else(|| native_abi_error("native global identity is invalid"))?;
        let ty = adapter
            .program
            .types()
            .type_id_at_index(type_index)
            .filter(|ty| adapter.program.global_type(&declaration) == Some(*ty))
            .ok_or_else(|| native_abi_error("native global type identity is invalid"))?;
        if !native_global_storage_type_supported(adapter.program, ty) {
            return Err(native_abi_error("native global type is unsupported"));
        }
        with_native_helper_roots_with_heap_allocation(
            runtime_context,
            adapter.state,
            &[],
            0,
            "panic while loading a native module global",
            |state| {
                let value = state.load_global_value(adapter.program, declaration, ty)?;
                let encoded = encode_native_resume_value(state, value, ty, adapter.program)?;
                let optional_null = encoded == VjValue::null()
                    && state.is_native_optional_heap_value(adapter.program, ty);
                if !optional_null && !state.native_value_tag_matches_type(ty, encoded.tag) {
                    return Err(native_abi_error(
                        "native global value has the wrong ABI type",
                    ));
                }
                Ok(encoded.payload as i64)
            },
        )
    })();
    match result {
        Ok(value) => value,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_global_store(
    context: *mut NativeRuntimeContext,
    module_index: u32,
    item_index: u32,
    type_index: u32,
    value_tag: u32,
    value_payload: i64,
) -> i32 {
    if context.is_null() {
        return 1;
    }
    // SAFETY: generated code passes the live invocation context.
    let runtime_context = unsafe { &mut *context };
    if runtime_context.user_data.is_null() {
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    }
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let result = (|| {
        let declaration = adapter
            .program
            .modules
            .iter()
            .flat_map(|module| &module.globals)
            .find(|global| {
                global.declaration.module.index() == module_index as usize
                    && global.declaration.item_index == item_index as usize
            })
            .map(|global| global.declaration)
            .ok_or_else(|| native_abi_error("native global identity is invalid"))?;
        let ty = adapter
            .program
            .types()
            .type_id_at_index(type_index)
            .filter(|ty| adapter.program.global_type(&declaration) == Some(*ty))
            .ok_or_else(|| native_abi_error("native global type identity is invalid"))?;
        let global = adapter
            .program
            .modules
            .iter()
            .flat_map(|module| &module.globals)
            .find(|global| global.declaration == declaration)
            .ok_or_else(|| native_abi_error("native global declaration is missing"))?;
        if !global.mutable
            || !native_global_storage_type_supported(adapter.program, ty)
            || !adapter.state.native_value_tag_matches_type(ty, value_tag)
        {
            return Err(native_abi_error(
                "native global store violates its checked type",
            ));
        }
        let native_value = VjValue {
            tag: value_tag,
            auxiliary: 0,
            payload: value_payload as u64,
        };
        with_native_helper_roots(
            runtime_context,
            adapter.state,
            &[native_value],
            "panic while storing a native module global",
            |state| {
                let value = decode_native_typed_value(native_value, ty, state, adapter.program)?;
                state.store_global_value(adapter.program, declaration, value, ty)
            },
        )
    })();
    match result {
        Ok(()) => 0,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            1
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_cell_store(
    context: *mut NativeRuntimeContext,
    cell_payload: i64,
    type_index: u32,
    value_tag: u32,
    value_payload: i64,
) -> i32 {
    if context.is_null() {
        return 1;
    }
    // SAFETY: generated code passes the live invocation context.
    let runtime_context = unsafe { &mut *context };
    if runtime_context.user_data.is_null() {
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    }
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let Some(ty) = adapter.program.types().type_id_at_index(type_index) else {
        adapter.error = Some(native_abi_error(
            "native shared-cell type identity is invalid",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    };
    if !adapter.state.native_value_tag_matches_type(ty, value_tag) {
        adapter.error = Some(native_abi_error(
            "native shared-cell value has the wrong ABI type",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    }
    let cell = VjValue {
        tag: VJ_VALUE_HEAP_HANDLE,
        auxiliary: 0,
        payload: cell_payload as u64,
    };
    let value = VjValue {
        tag: value_tag,
        auxiliary: 0,
        payload: value_payload as u64,
    };
    match with_native_helper_roots(
        runtime_context,
        adapter.state,
        &[cell, value],
        "panic while storing a native shared cell",
        |state| {
            let value = decode_native_typed_value(value, ty, state, adapter.program)?;
            state.store_native_cell(cell, value, ty, adapter.program.types())
        },
    ) {
        Ok(()) => 0,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            1
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
const _: NativeCellCreate = native_cell_create;
#[cfg(feature = "solution-native-baseline")]
const _: NativeCellLoad = native_cell_load;
#[cfg(feature = "solution-native-baseline")]
const _: NativeCellStore = native_cell_store;

#[cfg(not(feature = "solution-native-baseline"))]
unsafe extern "C" fn native_closure_create(
    context: *mut NativeRuntimeContext,
    _module_index: u32,
    _span_start: u32,
    _span_end: u32,
    _captures: *const NativeStructField,
    _capture_count: u64,
    _function_type_index: u32,
) -> i64 {
    if !context.is_null() {
        // SAFETY: the caller passes the active generated runtime context.
        unsafe { (*context).status = VjStatus::FAILED.0 };
    }
    0
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_struct_field(
    context: *mut NativeRuntimeContext,
    struct_payload: i64,
    module_index: u32,
    item_index: u32,
    type_index: u32,
    field_type_index: u32,
    field_index: u32,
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
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let type_id =
        match native_struct_type_identity(adapter.program, type_index, module_index, item_index) {
            Ok(type_id) => type_id,
            Err(error) => {
                adapter.error = Some(error);
                runtime_context.status = VjStatus::FAILED.0;
                return 0;
            }
        };
    let field_index = match usize::try_from(field_index) {
        Ok(index) => index,
        Err(_) => {
            adapter.error = Some(native_abi_error("native struct field index is invalid"));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
    };
    let handle = VjValue {
        tag: VJ_VALUE_HEAP_HANDLE,
        auxiliary: 0,
        payload: struct_payload as u64,
    };
    let Some(field_type) = adapter.program.types().type_id_at_index(field_type_index) else {
        adapter.error = Some(native_abi_error(
            "native struct field result type is invalid",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    let _field_kind = match adapter.program.types().get(field_type) {
        Ok(TypeKind::Builtin(BuiltinType::Int)) => 0,
        Ok(TypeKind::Builtin(BuiltinType::String)) => 1,
        Ok(TypeKind::Function { .. }) => 2,
        Ok(TypeKind::Builtin(BuiltinType::Bool)) => 3,
        _ if is_native_unit_enum(adapter.program, field_type) => 5,
        _ if native_struct_heap_field_type_supported(adapter.program, field_type) => 4,
        _ => {
            adapter.error = Some(native_abi_error(
                "native struct field result type is unsupported",
            ));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
    };
    match with_native_helper_roots(
        runtime_context,
        adapter.state,
        &[handle],
        "panic while reading a native nominal struct field",
        |state| {
            state
                .native_struct_field(handle, type_id, field_index, field_type)
                .map(|value| value.payload as i64)
        },
    ) {
        Ok(value) => value,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_struct_fields(
    context: *mut NativeRuntimeContext,
    struct_payload: i64,
    field_reads: *const NativeStructFieldRead,
    field_count: u64,
    output_values: *mut VjValue,
) -> i32 {
    if context.is_null() {
        return 1;
    }
    // SAFETY: generated code passes the active invocation context.
    let runtime_context = unsafe { &mut *context };
    if runtime_context.user_data.is_null() {
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    }
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let mut failure = |adapter: &mut NativeHostAdapter<'_, '_>, message: &'static str| {
        adapter.error = Some(native_abi_error(message));
        runtime_context.status = VjStatus::FAILED.0;
        1
    };
    let count = match usize::try_from(field_count) {
        Ok(count) if count > 0 && count <= 1024 => count,
        _ => return failure(adapter, "native struct field count is invalid"),
    };
    if field_reads.is_null() || output_values.is_null() {
        return failure(adapter, "native struct field buffers are invalid");
    }
    // SAFETY: generated code passes a stack array with exactly field_count
    // initialized descriptors; it remains live for this synchronous helper.
    let reads = unsafe { std::slice::from_raw_parts(field_reads, count) };
    let mut schemas = HashMap::new();
    let mut fields = Vec::with_capacity(count);
    for (output_index, read) in reads.iter().enumerate() {
        let owner_type = match native_struct_type_identity(
            adapter.program,
            read.owner_type_index,
            read.owner_module_index,
            read.owner_item_index,
        ) {
            Ok(type_id) => type_id,
            Err(error) => {
                adapter.error = Some(error);
                runtime_context.status = VjStatus::FAILED.0;
                return 1;
            }
        };
        let Some(field_type) = adapter
            .program
            .types()
            .type_id_at_index(read.field_type_index)
        else {
            return failure(adapter, "native struct field result type is invalid");
        };
        let owner_output_index = if read.owner_output_index == u32::MAX {
            None
        } else {
            match usize::try_from(read.owner_output_index) {
                Ok(index) if index < output_index => Some(index),
                _ => return failure(adapter, "native struct nested owner order is invalid"),
            }
        };
        let checked_fields = match schemas.entry(owner_type) {
            std::collections::hash_map::Entry::Occupied(entry) => entry.into_mut(),
            std::collections::hash_map::Entry::Vacant(entry) => {
                let Some(checked) = native_nominal_struct_fields(adapter.program, owner_type)
                else {
                    return failure(adapter, "native struct has no checked field layout");
                };
                entry.insert(checked)
            }
        };
        let field_index = match usize::try_from(read.field_index) {
            Ok(index) => index,
            Err(_) => return failure(adapter, "native struct field index is invalid"),
        };
        if checked_fields
            .get(field_index)
            .is_none_or(|checked| checked.ty != field_type)
        {
            return failure(
                adapter,
                "native struct field descriptor differs from its checked layout",
            );
        }
        let supported = matches!(
            adapter.program.types().get(field_type),
            Ok(TypeKind::Builtin(
                BuiltinType::Int | BuiltinType::Float | BuiltinType::String | BuiltinType::Bool
            )) | Ok(TypeKind::Function { .. })
        ) || is_native_unit_enum(adapter.program, field_type)
            || native_struct_heap_field_type_supported(adapter.program, field_type);
        if !supported {
            return failure(adapter, "native struct field result type is unsupported");
        }
        fields.push((owner_output_index, owner_type, field_index, field_type));
    }
    let handle = VjValue {
        tag: VJ_VALUE_HEAP_HANDLE,
        auxiliary: 0,
        payload: struct_payload as u64,
    };
    let values = match with_native_helper_roots(
        runtime_context,
        adapter.state,
        &[handle],
        "panic while reading checked native nominal struct fields",
        |state| {
            let mut values = Vec::<VjValue>::with_capacity(fields.len());
            for (owner_index, owner_type, field_index, field_type) in &fields {
                let owner = match owner_index {
                    Some(index) => {
                        let value = values.get(*index).copied().ok_or_else(|| {
                            native_abi_error("native struct nested owner result is missing")
                        })?;
                        if value.tag != VJ_VALUE_HEAP_HANDLE {
                            return Err(native_abi_error(
                                "native struct nested owner is not a heap handle",
                            ));
                        }
                        value
                    }
                    None => handle,
                };
                let value =
                    state.native_struct_field(owner, *owner_type, *field_index, *field_type)?;
                if !native_value_tag_matches_type(adapter.program, *field_type, value.tag) {
                    return Err(native_abi_error(
                        "native struct field value does not match its checked type",
                    ));
                }
                values.push(value);
            }
            Ok(values)
        },
    ) {
        Ok(values) => values,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            return 1;
        }
    };
    // SAFETY: output_values points to the generated frame's field_count-value
    // output slot, disjoint from the descriptor slot.
    unsafe { std::ptr::copy_nonoverlapping(values.as_ptr(), output_values, values.len()) };
    0
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_struct_set(
    context: *mut NativeRuntimeContext,
    struct_payload: i64,
    module_index: u32,
    item_index: u32,
    type_index: u32,
    field_type_index: u32,
    field_index: u32,
    value_tag: u32,
    value_payload: i64,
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
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let type_id =
        match native_struct_type_identity(adapter.program, type_index, module_index, item_index) {
            Ok(type_id) => type_id,
            Err(error) => {
                adapter.error = Some(error);
                runtime_context.status = VjStatus::FAILED.0;
                return 0;
            }
        };
    let field_index = match usize::try_from(field_index) {
        Ok(index) => index,
        Err(_) => {
            adapter.error = Some(native_abi_error(
                "native struct assignment field index is invalid",
            ));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
    };
    let Some(field_type) = adapter.program.types().type_id_at_index(field_type_index) else {
        adapter.error = Some(native_abi_error(
            "native struct assignment field type is invalid",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    if !adapter
        .state
        .native_value_tag_matches_type(field_type, value_tag)
    {
        adapter.error = Some(native_abi_error(
            "native struct assignment value has the wrong checked ABI type",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    let value_arena_id = adapter.state.native_value_arena_id();
    let struct_handle = VjValue {
        tag: VJ_VALUE_HEAP_HANDLE,
        auxiliary: value_arena_id,
        payload: struct_payload as u64,
    };
    let value = VjValue {
        tag: value_tag,
        auxiliary: if value_tag == VJ_VALUE_HEAP_HANDLE {
            value_arena_id
        } else {
            0
        },
        payload: value_payload as u64,
    };
    let mut roots = [struct_handle; 2];
    let root_count = if value.tag == VJ_VALUE_HEAP_HANDLE {
        roots[1] = value;
        2
    } else if let Some(closure) = value.as_native_closure_handle(value_arena_id) {
        roots[1] = closure;
        2
    } else {
        1
    };
    match with_native_helper_roots_with_heap_allocation(
        runtime_context,
        adapter.state,
        &roots[..root_count],
        1,
        "panic while assigning a native nominal struct field",
        |state| {
            let decoded = decode_native_typed_value(value, field_type, state, adapter.program)?;
            if !native_runtime_value_matches_field_type(
                state,
                adapter.program,
                &decoded,
                field_type,
            ) {
                return Err(native_abi_error(
                    "native struct assignment value does not match its checked field type",
                ));
            }
            state.set_native_struct_field_abi(
                struct_handle,
                type_id,
                field_index,
                field_type,
                value,
            )
        },
    ) {
        Ok(updated) => updated.payload as i64,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
const _: NativeStructFieldSet = native_struct_set;

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_enum_construct(
    context: *mut NativeRuntimeContext,
    module_index: u32,
    item_index: u32,
    variant_index: u32,
    type_index: u32,
    payloads: *const NativeEnumPayload,
    payload_count: u64,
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
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let declaration =
        match native_struct_declaration(adapter.program, type_index, module_index, item_index) {
            Ok(declaration) => declaration,
            Err(error) => {
                adapter.error = Some(error);
                runtime_context.status = VjStatus::FAILED.0;
                return 0;
            }
        };
    let variant = match usize::try_from(variant_index) {
        Ok(variant) => variant,
        Err(_) => {
            adapter.error = Some(native_abi_error("native enum variant index is invalid"));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
    };
    let count = match usize::try_from(payload_count) {
        Ok(count)
            if count <= crate::native_values::MAX_NATIVE_STRUCT_FIELDS
                && adapter
                    .program
                    .enum_variant_payload_count(declaration, variant)
                    == Some(count) =>
        {
            count
        }
        _ => {
            adapter.error = Some(native_abi_error(
                "native enum constructor payload does not match its checked variant",
            ));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
    };
    if count > 0 && payloads.is_null() {
        adapter.error = Some(native_abi_error("native enum payload pointer is null"));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    // SAFETY: generated code passes `count` payload records in a live stack
    // slot; count is bounded above before forming this slice. Zero-payload
    // enum variants use a null pointer and an empty slice.
    let payloads = if count == 0 {
        &[]
    } else {
        // SAFETY: nonzero count was checked above and the generated stack slot
        // contains exactly this many ABI records.
        unsafe { std::slice::from_raw_parts(payloads, count) }
    };
    let mut handles = Vec::with_capacity(count);
    let mut values = Vec::with_capacity(count);
    for payload in payloads {
        if payload.reserved != 0 {
            adapter.error = Some(native_abi_error("native enum payload is malformed"));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
        let Some(payload_type) = adapter
            .program
            .types()
            .type_id_at_index(payload.value_type_index)
        else {
            adapter.error = Some(native_abi_error("native enum payload type is invalid"));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        };
        let expected_tag = adapter.state.native_type_tag(payload_type);
        let nullable_null = adapter
            .state
            .is_native_optional_heap_value(adapter.program, payload_type)
            && payload.value_tag == VJ_VALUE_NULL
            && payload.value_auxiliary == 0
            && payload.value_payload == 0;
        if expected_tag != Some(payload.value_tag) && !nullable_null {
            adapter.error = Some(native_abi_error(
                "native enum payload tag does not match its checked type",
            ));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
        let value = VjValue {
            tag: payload.value_tag,
            auxiliary: payload.value_auxiliary,
            payload: payload.value_payload,
        };
        if value.tag == VJ_VALUE_HEAP_HANDLE {
            handles.push(value);
        }
        values.push((value, payload_type));
    }
    let program = adapter.program;
    match with_native_helper_roots(
        runtime_context,
        adapter.state,
        &handles,
        "panic while constructing a native enum value",
        |state| {
            let values = values
                .into_iter()
                .map(|(value, expected_type)| {
                    let decoded = decode_native_typed_value(value, expected_type, state, program)?;
                    if !state.native_value_matches_type(&decoded, expected_type, program.types()) {
                        return Err(native_abi_error(
                            "native enum payload value does not match its checked type",
                        ));
                    }
                    Ok(decoded)
                })
                .collect::<Result<Vec<_>, _>>()?;
            state.create_native_enum(declaration, variant, values)
        },
    ) {
        Ok(value) => value.payload as i64,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_enum_tag(
    context: *mut NativeRuntimeContext,
    enum_payload: i64,
    module_index: u32,
    item_index: u32,
    type_index: u32,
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
    // SAFETY: user_data points to the adapter paired with this context.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let declaration =
        match native_struct_declaration(adapter.program, type_index, module_index, item_index) {
            Ok(declaration) => declaration,
            Err(error) => {
                adapter.error = Some(error);
                runtime_context.status = VjStatus::FAILED.0;
                return 0;
            }
        };
    let handle = VjValue {
        tag: VJ_VALUE_HEAP_HANDLE,
        auxiliary: 0,
        payload: enum_payload as u64,
    };
    match with_native_helper_roots(
        runtime_context,
        adapter.state,
        &[handle],
        "panic while reading a native enum tag",
        |state| {
            let (actual, variant, payload_count) = state.native_enum_details(handle)?;
            if actual != declaration
                || adapter.program.enum_variant_payload_count(actual, variant)
                    != Some(payload_count)
            {
                return Err(native_abi_error(
                    "native enum value does not match its checked schema",
                ));
            }
            i64::try_from(variant)
                .map_err(|_| native_abi_error("native enum variant index exceeds ABI range"))
        },
    ) {
        Ok(value) => value,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_enum_payload(
    context: *mut NativeRuntimeContext,
    enum_payload: i64,
    type_index: u32,
    variant_index: u32,
    payload_index: u32,
    result_type_index: u32,
    expected_tag: u32,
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
    // SAFETY: user_data points to the adapter paired with this context.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let Some(enum_type) = adapter.program.types().type_id_at_index(type_index) else {
        adapter.error = Some(native_abi_error("native enum type identity is invalid"));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    let Ok(TypeKind::Nominal {
        declaration,
        arguments: _,
    }) = adapter.program.types().get(enum_type)
    else {
        adapter.error = Some(native_abi_error(
            "native enum payload receiver is not nominal",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    let declaration = *declaration;
    let variant = variant_index as usize;
    let payload_index = payload_index as usize;
    let Some(payload_count) = adapter
        .program
        .enum_variant_payload_count(declaration, variant)
    else {
        adapter.error = Some(native_abi_error("native enum variant identity is invalid"));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    let Some(result_type) = adapter.program.types().type_id_at_index(result_type_index) else {
        adapter.error = Some(native_abi_error(
            "native enum payload result type is invalid",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    if adapter.state.native_type_tag(result_type) != Some(expected_tag) {
        adapter.error = Some(native_abi_error(
            "native enum payload result tag is invalid",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    let handle = VjValue {
        tag: VJ_VALUE_HEAP_HANDLE,
        auxiliary: 0,
        payload: enum_payload as u64,
    };
    match with_native_helper_roots(
        runtime_context,
        adapter.state,
        &[handle],
        "panic while reading a native enum payload",
        |state| {
            let value = state.native_enum_payload(
                handle,
                declaration,
                variant,
                payload_index,
                payload_count,
                result_type,
                adapter.program.types(),
            )?;
            encode_native_typed_value(value, result_type, state, adapter.program)
                .map(|value| value.payload as i64)
        },
    ) {
        Ok(value) => value,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
fn native_struct_array_declaration(
    program: &TypedCfgProgram<'_>,
    array_type_index: u32,
    module_index: u32,
    item_index: u32,
) -> Result<DeclarationId, RuntimeError> {
    let Some(array_type) = program.types().type_id_at_index(array_type_index) else {
        return Err(native_abi_error(
            "native struct-array type identity is invalid",
        ));
    };
    let expected_module = usize::try_from(module_index)
        .map_err(|_| native_abi_error("native struct-array module index is invalid"))?;
    let expected_item = usize::try_from(item_index)
        .map_err(|_| native_abi_error("native struct-array item index is invalid"))?;
    let Ok(TypeKind::Array(element_type)) = program.types().get(array_type) else {
        return Err(native_abi_error(
            "native struct-array result is not an array",
        ));
    };
    match program.types().get(*element_type) {
        Ok(TypeKind::Nominal {
            declaration,
            arguments,
        }) if declaration.module.index() == expected_module
            && declaration.item_index == expected_item
            && arguments.is_empty() =>
        {
            Ok(*declaration)
        }
        _ => Err(native_abi_error(
            "native struct-array element declaration does not match its checked type",
        )),
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_struct_array_literal(
    context: *mut NativeRuntimeContext,
    module_index: u32,
    item_index: u32,
    array_type_index: u32,
    elements: *const VjValue,
    element_count: u64,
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
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let declaration = match native_struct_array_declaration(
        adapter.program,
        array_type_index,
        module_index,
        item_index,
    ) {
        Ok(declaration) => declaration,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
    };
    let element_count = match usize::try_from(element_count) {
        Ok(count) if count <= crate::native_values::MAX_NATIVE_INT_ARRAY_LENGTH => count,
        _ => {
            adapter.error = Some(native_abi_error("native struct-array length is invalid"));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
    };
    if element_count > 0 && elements.is_null() {
        adapter.error = Some(native_abi_error(
            "native struct-array element pointer is null",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    // SAFETY: generated code owns exactly `element_count` VjValue records in
    // a stack slot that remains live through this helper call.
    let elements = if element_count == 0 {
        &[][..]
    } else {
        unsafe { std::slice::from_raw_parts(elements, element_count) }
    };
    if elements
        .iter()
        .any(|element| element.tag != VJ_VALUE_HEAP_HANDLE || element.auxiliary != 0)
    {
        adapter.error = Some(native_abi_error(
            "native struct-array element handle is malformed",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    let handles = elements.to_vec();
    let helper_handles = handles.clone();
    match with_native_helper_roots(
        runtime_context,
        adapter.state,
        &handles,
        "panic while creating a native nominal struct array",
        |state| state.create_native_nominal_struct_array(declaration, helper_handles),
    ) {
        Ok(handle) => handle.payload as i64,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_struct_array_index(
    context: *mut NativeRuntimeContext,
    array_payload: i64,
    index: i64,
    array_type_index: u32,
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
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let Some(array_type) = adapter.program.types().type_id_at_index(array_type_index) else {
        adapter.error = Some(native_abi_error(
            "native struct-array index type is invalid",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    let (element_type, declaration) = match adapter.program.types().get(array_type) {
        Ok(TypeKind::Array(element_type)) => match adapter.program.types().get(*element_type) {
            Ok(TypeKind::Nominal {
                declaration,
                arguments,
            }) if arguments.is_empty() => (*element_type, *declaration),
            _ => {
                adapter.error = Some(native_abi_error(
                    "native struct-array element type is not supported",
                ));
                runtime_context.status = VjStatus::FAILED.0;
                return 0;
            }
        },
        _ => {
            adapter.error = Some(native_abi_error(
                "native struct-array index receiver is not array",
            ));
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
    };
    let handle = VjValue {
        tag: VJ_VALUE_HEAP_HANDLE,
        auxiliary: 0,
        payload: array_payload as u64,
    };
    match with_native_helper_roots(
        runtime_context,
        adapter.state,
        &[handle],
        "panic while indexing a native nominal struct array",
        |state| state.native_nominal_struct_array_index(handle, index, declaration, element_type),
    ) {
        Ok(value) => value.payload as i64,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

const _: crate::native_abi::VjHostCallFn = native_host_call_thunk;
#[cfg(feature = "solution-native-baseline")]
const _: NativeStringLiteral = native_string_literal;
#[cfg(feature = "solution-native-baseline")]
const _: NativeStringConcat = native_string_concat;
#[cfg(feature = "solution-native-baseline")]
const _: NativeIntegerDivision = native_integer_division;
#[cfg(feature = "solution-native-baseline")]
const _: NativeOptionalIntUnwrap = native_optional_int_unwrap;
#[cfg(feature = "solution-native-baseline")]
const _: NativeOptionalIntWrap = native_optional_int_wrap;
#[cfg(feature = "solution-native-baseline")]
const _: NativeStringCompare = native_string_compare;
#[cfg(feature = "solution-native-baseline")]
const _: NativeIntArrayLiteral = native_int_array_literal;
#[cfg(feature = "solution-native-baseline")]
const _: NativeIntArrayIndex = native_int_array_index;
#[cfg(feature = "solution-native-baseline")]
const _: NativeStringArrayLiteral = native_string_array_literal;
#[cfg(feature = "solution-native-baseline")]
const _: NativeStringArrayIndex = native_string_array_index;
#[cfg(feature = "solution-native-baseline")]
const _: NativeArrayLength = native_array_length;
#[cfg(feature = "solution-native-baseline")]
const _: NativeValueArrayLiteral = native_value_array_literal;
#[cfg(feature = "solution-native-baseline")]
const _: NativeValueArrayIndex = native_value_array_index;
#[cfg(feature = "solution-native-baseline")]
const _: NativeStructLiteral = native_struct_literal;
#[cfg(feature = "solution-native-baseline")]
const _: NativeStructFieldAccess = native_struct_field;
#[cfg(feature = "solution-native-baseline")]
const _: NativeStructFieldsAccess = native_struct_fields;
#[cfg(feature = "solution-native-baseline")]
const _: NativeEnumConstruct = native_enum_construct;
#[cfg(feature = "solution-native-baseline")]
const _: NativeEnumTag = native_enum_tag;
#[cfg(feature = "solution-native-baseline")]
const _: NativeEnumPayloadAccess = native_enum_payload;
#[cfg(feature = "solution-native-baseline")]
const _: NativeStructArrayLiteral = native_struct_array_literal;
#[cfg(feature = "solution-native-baseline")]
const _: NativeStructArrayIndex = native_struct_array_index;
#[cfg(feature = "solution-native-baseline")]
const _: NativeArrayAppend = native_array_append;
#[cfg(feature = "solution-native-baseline")]
const _: NativeArraySet = native_array_set;
#[cfg(feature = "solution-native-baseline")]
const _: NativeClosureCreate = native_closure_create;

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
        if let Some(closure) = value.as_native_closure_handle(arena_id) {
            value = closure;
        }
        if value.tag == VJ_VALUE_HEAP_HANDLE && !value.is_nullable_heap_handle_sentinel() {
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
    #[cfg(feature = "execution-diagnostics")]
    let mut diagnostic_source_hit = false;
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
        #[cfg(feature = "execution-diagnostics")]
        let diagnostic_root_start = roots.len();
        let value_count = usize::try_from(root_frame.value_count)
            .ok()
            .filter(|count| *count <= MAX_NATIVE_ROOT_SLOTS)
            .ok_or_else(|| native_abi_error("native safepoint root count is invalid"))?;
        #[cfg(not(all(
            feature = "solution-native-baseline",
            feature = "execution-diagnostics"
        )))]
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
        #[cfg(feature = "execution-diagnostics")]
        if root_frame.reserved == 12_631 {
            diagnostic_source_hit = true;
            eprintln!(
                "[VJ_NATIVE_SAFETYPOINT_RUNTIME_ROOTS] count={} roots={:?}",
                roots.len() - diagnostic_root_start,
                roots[diagnostic_root_start..]
                    .iter()
                    .map(|root| (root.tag, root.auxiliary, root.payload))
                    .collect::<Vec<_>>(),
            );
            let mut frame = safepoint_roots;
            while !frame.is_null() {
                // SAFETY: this diagnostic walks the same live activation chain
                // validated above and does not retain its stack-backed nodes.
                let current = unsafe { &*frame };
                let source = current.reserved.checked_sub(1).map(|value| value as usize);
                if let Some(source) =
                    source.filter(|source| (5_000..=8_200).contains(source) || *source == 12_630)
                {
                    let count = usize::try_from(current.value_count).unwrap_or(0);
                    let values = if count == 0 || current.values.is_null() {
                        Vec::new()
                    } else {
                        // SAFETY: value_count and the stack-backed values range
                        // were validated for this root node above.
                        unsafe { std::slice::from_raw_parts(current.values, count) }
                            .iter()
                            .map(|value| (value.tag, value.auxiliary, value.payload))
                            .collect()
                    };
                    eprintln!(
                        "[VJ_NATIVE_SAFETYPOINT_FRAME_ROOTS] source={source} values={values:?}"
                    );
                }
                frame = current.previous;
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
    if slot_count > 0 && frame.slot_tags.is_null() {
        return Err(native_abi_error(
            "native safepoint slot-tag pointer is null",
        ));
    }
    if slot_count > 0 && frame.initialized.is_null() {
        return Err(native_abi_error(
            "native safepoint initialization pointer is null",
        ));
    }
    if argument_count > 0 && frame.arguments.is_null() {
        return Err(native_abi_error(
            "native safepoint argument pointer is null",
        ));
    }
    // SAFETY: the frame ABI counts and pointers are created together by
    // NativeActivation::invoke and remain live for the complete helper call.
    if slot_count > 0 {
        let payloads = unsafe { std::slice::from_raw_parts(frame.values, slot_count) };
        let tags = unsafe { std::slice::from_raw_parts(frame.slot_tags, slot_count) };
        let initialized = unsafe { std::slice::from_raw_parts(frame.initialized, slot_count) };
        for ((&payload, &tag), &is_initialized) in
            payloads.iter().zip(tags).zip(initialized)
        {
            if is_initialized == 0 {
                continue;
            }
            let value = VjValue {
                tag,
                auxiliary: 0,
                payload,
            };
            push_heap_handle(&mut roots, value, value_arena_id);
            push_task_handle(&mut roots, value, task_arena_id);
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
    #[cfg(feature = "execution-diagnostics")]
    if diagnostic_source_hit {
        eprintln!(
            "[VJ_NATIVE_SAFETYPOINT_COMPLETE_ROOTS] count={} roots={:?}",
            roots.len(),
            roots
                .iter()
                .map(|root| (root.tag, root.auxiliary, root.payload))
                .collect::<Vec<_>>(),
        );
    }
    Ok(roots)
}

#[cfg(all(
    feature = "solution-native-baseline",
    feature = "execution-diagnostics"
))]
unsafe fn native_safepoint_source_start(
    safepoint_roots: *mut NativeSafepointRoots,
) -> Option<usize> {
    if safepoint_roots.is_null() {
        return None;
    }
    // SAFETY: published root nodes remain linked only while their generated
    // activation is live on this owner thread.
    let root_frame = unsafe { &*safepoint_roots };
    root_frame
        .reserved
        .checked_sub(1)
        .map(|source_start| source_start as usize)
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
        adapter.error = Some(native_abi_error(&format!(
            "native async-call target {}:{} was not compiled",
            declaration.module.index(),
            declaration.item_index
        )));
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    };
    let expected_argument_count = function
        .parameters
        .len()
        .checked_add(function.captures.len());
    let defer_child = runtime_context.defer_async_child == 1;
    let call_result = runtime_context.defer_call_result == 1;
    runtime_context.defer_async_child = 0;
    runtime_context.defer_call_result = 0;
    let valid_activation_kind = if function.asynchronous {
        !call_result
    } else {
        call_result && defer_child && entry.allows_sync_call
    };
    if !valid_activation_kind || expected_argument_count != Some(argument_count) {
        adapter.error = Some(native_abi_error(&format!(
            "native activation signature is inconsistent for {}:{} (async={}, args={argument_count}, expected={expected_argument_count:?}, defer_child={defer_child}, call_result={call_result}, sync_activation={})",
            declaration.module.index(),
            declaration.item_index,
            function.asynchronous,
            entry.allows_sync_call,
        )));
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    }
    #[cfg(feature = "execution-diagnostics")]
    let task_creation_started = std::time::Instant::now();
    let task_arena_id = adapter.state.native_task_arena_id();
    let value_arena_id = adapter.state.native_value_arena_id();
    let normalize_native_argument = |mut native: VjValue| {
        if native.tag == VJ_VALUE_TASK_HANDLE && native.auxiliary == 0 {
            native.auxiliary = task_arena_id;
        } else if native.tag == VJ_VALUE_HEAP_HANDLE && native.auxiliary == 0 {
            native.auxiliary = value_arena_id;
        }
        native
    };
    for (index, parameter) in function.parameters.iter().enumerate() {
        match validate_native_task_argument(
            normalize_native_argument(native_arguments[index]),
            parameter.ty,
            adapter.state,
            adapter.program,
            function.module,
            task_arena_id,
            value_arena_id,
        ) {
            Ok(()) => {}
            Err(error) => {
                adapter.error = Some(error);
                runtime_context.status = VjStatus::FAILED.0;
                return 1;
            }
        }
    }
    for (index, capture) in function.captures.iter().enumerate() {
        let argument_index = function.parameters.len() + index;
        let validated = match capture.mode {
            crate::typed_hir::CaptureMode::Value => validate_native_task_argument(
                normalize_native_argument(native_arguments[argument_index]),
                capture.ty,
                adapter.state,
                adapter.program,
                function.module,
                task_arena_id,
                value_arena_id,
            ),
            crate::typed_hir::CaptureMode::SharedCell => {
                let native = normalize_native_argument(native_arguments[argument_index]);
                if native.tag != VJ_VALUE_HEAP_HANDLE || native.auxiliary != value_arena_id {
                    Err(RuntimeError {
                        module: Some(function.module),
                        span: Some(crate::syntax::Span { start: 0, end: 0 }),
                        kind: RuntimeErrorKind::ArgumentTypeMismatch,
                    })
                } else {
                    adapter
                        .state
                        .native_cell_reference(native, capture.ty, adapter.program.types())
                        .map(|_| ())
                }
            }
        };
        match validated {
            Ok(()) => {}
            Err(error) => {
                adapter.error = Some(error);
                runtime_context.status = VjStatus::FAILED.0;
                return 1;
            }
        }
    }
    #[cfg(feature = "execution-diagnostics")]
    let native_task_argument_decode_ns = task_creation_started.elapsed().as_nanos();
    #[cfg(feature = "execution-diagnostics")]
    let activation_setup_started = std::time::Instant::now();
    let mut activation = adapter.state.take_native_activation(
        entry.continuation_slot_count,
        native_arguments.len(),
        entry.cancellation_resume_states.clone(),
        entry.continuation_slot_tags.clone(),
    );
    activation.set_initial_arguments_from_native(native_arguments);
    let native_roots = match unsafe {
        native_safepoint_values(
            std::ptr::null_mut(),
            &[],
            runtime_context.safepoint_roots,
            value_arena_id,
            task_arena_id,
        )
    } {
        Ok(roots) => roots,
        Err(error) => {
            adapter.state.recycle_native_activation(activation);
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            return 1;
        }
    };
    #[cfg(feature = "execution-diagnostics")]
    adapter
        .state
        .set_diagnostic_native_safepoint_source(unsafe {
            native_safepoint_source_start(runtime_context.safepoint_roots)
        });
    adapter.state.begin_native_safepoint(native_roots);
    #[cfg(feature = "execution-diagnostics")]
    let native_task_activation_setup_ns = activation_setup_started.elapsed().as_nanos();
    #[cfg(feature = "execution-diagnostics")]
    let record_insert_started = std::time::Instant::now();
    let task = match adapter.state.create_native_task(
        function,
        function.parameters.len(),
        function.captures.len(),
        activation,
        entry.step,
        call_result,
    ) {
        Ok(task) => task,
        Err(error) => {
            let root_scope = adapter.state.end_native_safepoint();
            adapter.error = Some(error);
            if root_scope.is_err() {
                adapter.error = Some(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
            }
            runtime_context.status = VjStatus::FAILED.0;
            return 1;
        }
    };
    #[cfg(feature = "execution-diagnostics")]
    let native_task_record_insert_ns = record_insert_started.elapsed().as_nanos();
    #[cfg(feature = "execution-diagnostics")]
    let initial_execution_started = std::time::Instant::now();
    if defer_child {
        if runtime_context.pending_async_child.replace(task).is_some() {
            adapter.error = Some(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
            runtime_context.status = VjStatus::FAILED.0;
            return 1;
        }
        runtime_context.pending_call_result = u32::from(call_result);
        runtime_context.status = NATIVE_ACTIVATION_STATUS;
    } else {
        crate::execution::start_native_task_immediately(
            adapter.program,
            adapter.state,
            adapter.host,
            task,
        );
    }
    #[cfg(feature = "execution-diagnostics")]
    let native_task_initial_execution_ns = initial_execution_started.elapsed().as_nanos();
    #[cfg(feature = "execution-diagnostics")]
    let safepoint_cleanup_started = std::time::Instant::now();
    if adapter.state.end_native_safepoint().is_err() {
        adapter.error = Some(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    }
    #[cfg(feature = "execution-diagnostics")]
    let native_task_safepoint_cleanup_ns = safepoint_cleanup_started.elapsed().as_nanos();
    #[cfg(feature = "execution-diagnostics")]
    let native_task_create_boundary_ns = task_creation_started.elapsed().as_nanos();
    #[cfg(feature = "execution-diagnostics")]
    let result_encode_started = std::time::Instant::now();
    let encoded_task = adapter.state.encode_native_task(task);
    #[cfg(feature = "execution-diagnostics")]
    adapter.state.note_native_task_creation(
        native_task_create_boundary_ns,
        crate::execution::NativeTaskCreationTimes {
            argument_decode_ns: native_task_argument_decode_ns,
            activation_setup_ns: native_task_activation_setup_ns,
            record_insert_ns: native_task_record_insert_ns,
            initial_execution_ns: native_task_initial_execution_ns,
            safepoint_cleanup_ns: native_task_safepoint_cleanup_ns,
            result_encode_ns: result_encode_started.elapsed().as_nanos(),
        },
    );
    match encoded_task {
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
    expected_type_index: u32,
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
    let expected_type = adapter
        .program
        .types()
        .type_id_at_index(expected_type_index);
    let valid = match expected_tag {
        VJ_VALUE_NULL if value == VjValue::null() => Some(0),
        VJ_VALUE_INT => value
            .as_integer()
            .filter(|discriminant| {
                expected_type.is_some_and(|ty| {
                    if is_native_unit_enum(adapter.program, ty) {
                        usize::try_from(*discriminant).is_ok_and(|variant| {
                            native_unit_enum_variant_is_valid(adapter.program, ty, variant)
                        })
                    } else {
                        is_builtin(adapter.program, Some(ty), BuiltinType::Int)
                    }
                })
            })
            .map(|_| value.payload as i64),
        VJ_VALUE_BOOL => value.as_boolean().map(i64::from),
        VJ_VALUE_FLOAT64 => value.as_float64().map(|_| value.payload as i64),
        VJ_VALUE_HEAP_HANDLE if value == VjValue::null() => expected_type
            .filter(|ty| {
                adapter
                    .state
                    .is_native_optional_heap_value(adapter.program, *ty)
            })
            .map(|_| 0),
        VJ_VALUE_HEAP_HANDLE if value.auxiliary == adapter.state.native_value_arena_id() => {
            expected_type.and_then(|expected_type| {
                adapter
                    .state
                    .decode_native_heap_value(value)
                    .ok()
                    .filter(|decoded| {
                        adapter.state.native_value_matches_type(
                            decoded,
                            expected_type,
                            adapter.program.types(),
                        )
                    })
                    .map(|_| value.payload as i64)
            })
        }
        VJ_VALUE_TASK_HANDLE => expected_type
            .filter(|ty| matches!(adapter.program.types().get(*ty), Ok(TypeKind::Task(_))))
            .and_then(|_| adapter.state.decode_native_task(value).ok())
            .map(|_| value.payload as i64),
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
        #[cfg(feature = "execution-diagnostics")]
        {
            self.state.note_native_host_adapter_call();
        }
        let ordinal = usize::try_from(ordinal)
            .map_err(|_| native_abi_error("native host function ordinal is invalid"))?;
        const PRELUDE_MODULE_INDEX: u32 = u32::MAX;
        #[cfg(feature = "execution-diagnostics")]
        let decode_started = std::time::Instant::now();
        let runtime_arguments = arguments
            .iter()
            .copied()
            .map(|value| decode_host_argument(value, self.state, self.program))
            .collect::<Result<Vec<_>, _>>()?;
        #[cfg(feature = "execution-diagnostics")]
        self.state
            .note_native_host_decode(decode_started.elapsed().as_nanos());
        let result_type = self
            .program
            .types()
            .type_id_at_index(expected_result_type_index)
            .ok_or_else(|| native_abi_error("native host result type identity is invalid"))?;
        if self.state.native_type_tag(result_type) != Some(expected_tag) {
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
        #[cfg(feature = "execution-diagnostics")]
        let encode_started = std::time::Instant::now();
        let encoded = encode_host_result(value, self.state, self.program, result_type)?;
        #[cfg(feature = "execution-diagnostics")]
        self.state
            .note_native_host_encode(encode_started.elapsed().as_nanos());
        let nullable_heap_value = self
            .state
            .is_native_optional_heap_value(self.program, result_type)
            && encoded.tag == VJ_VALUE_NULL
            && encoded == VjValue::null();
        if encoded.tag != expected_tag && !nullable_heap_value {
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

#[cfg(feature = "solution-native-baseline")]
fn validate_native_task_argument(
    native: VjValue,
    ty: crate::types::TypeId,
    state: &ExecutionState<'_>,
    program: &TypedCfgProgram<'_>,
    module: ModuleId,
    task_arena_id: u32,
    value_arena_id: u32,
) -> Result<(), RuntimeError> {
    let mismatch = || RuntimeError {
        module: Some(module),
        span: Some(crate::syntax::Span { start: 0, end: 0 }),
        kind: RuntimeErrorKind::ArgumentTypeMismatch,
    };
    if !state.native_value_tag_matches_type(ty, native.tag)
        || (native.tag == VJ_VALUE_TASK_HANDLE && native.auxiliary != task_arena_id)
        || (native.tag == VJ_VALUE_HEAP_HANDLE && native.auxiliary != value_arena_id)
        || (!matches!(native.tag, VJ_VALUE_TASK_HANDLE | VJ_VALUE_HEAP_HANDLE)
            && native.auxiliary != 0)
    {
        return Err(mismatch());
    }
    if is_function_type(program, ty) {
        let closure_handle = native
            .as_native_closure_handle(value_arena_id)
            .or_else(|| (native.tag == VJ_VALUE_HEAP_HANDLE).then_some(native));
        if let Some(closure_handle) = closure_handle {
            let Ok(RuntimeValue::Closure(closure)) = state.decode_native_heap_value(closure_handle)
            else {
                return Err(mismatch());
            };
            return state
                .native_closure_matches_function_type(closure, ty)
                .then_some(())
                .ok_or_else(mismatch);
        }
        if let Some((module_index, item_index)) = native.as_function_id() {
            let declaration = DeclarationId {
                module: ModuleId::from_index(module_index),
                item_index: item_index as usize,
            };
            return native_function_type_matches(program, ty, declaration)
                .then_some(())
                .ok_or_else(mismatch);
        }
        return Err(mismatch());
    }
    if native.tag == VJ_VALUE_TASK_HANDLE {
        let Ok(TypeKind::Task(result_type)) = program.types().get(ty) else {
            return Err(mismatch());
        };
        return state
            .validate_native_await(native, *result_type)
            .map(|_| ())
            .map_err(|_| mismatch());
    }
    if native.tag == VJ_VALUE_HEAP_HANDLE {
        return state
            .native_heap_value_matches_prevalidated_type(native, ty, program)
            .then_some(())
            .ok_or_else(mismatch);
    }
    if native.tag == VJ_VALUE_FUNCTION_ID {
        return Err(mismatch());
    }
    if is_native_unit_enum(program, ty) {
        let Some(discriminant) = native.as_integer() else {
            return Err(mismatch());
        };
        return usize::try_from(discriminant)
            .ok()
            .filter(|variant| native_unit_enum_variant_is_valid(program, ty, *variant))
            .map(|_| ())
            .ok_or_else(mismatch);
    }
    let decoded = decode_native_typed_value(native, ty, state, program).map_err(|_| mismatch())?;
    state
        .native_value_matches_prevalidated_type(&decoded, ty, program)
        .then_some(())
        .ok_or_else(mismatch)
}

fn decode_host_argument(
    mut value: VjValue,
    state: &ExecutionState<'_>,
    program: &TypedCfgProgram<'_>,
) -> Result<RuntimeValue, RuntimeError> {
    if value.tag == VJ_VALUE_TASK_HANDLE {
        if value.auxiliary == 0 {
            value.auxiliary = state.native_task_arena_id();
        }
        return state.decode_native_task(value).map(RuntimeValue::Task);
    }
    if let Some(closure) = value.as_native_closure_handle(state.native_value_arena_id()) {
        return state.decode_native_heap_value(closure);
    }
    if value.tag == VJ_VALUE_FUNCTION_ID {
        let Some((module_index, item_index)) = value.as_function_id() else {
            return Err(native_abi_error(
                "native callback function identity is malformed",
            ));
        };
        let declaration = DeclarationId {
            module: ModuleId::from_index(module_index),
            item_index: item_index as usize,
        };
        let Some(function) = find_declaration(program, declaration) else {
            return Err(native_abi_error(
                "native callback function identity is not present in the checked program",
            ));
        };
        if function.declaration == Some(declaration) && function.captures.is_empty() {
            return Ok(RuntimeValue::Function(declaration));
        }
        return Err(native_abi_error(
            "native callback function identity is not a supported checked callable",
        ));
    }
    #[cfg(feature = "solution-native-baseline")]
    if value.tag == VJ_VALUE_HEAP_HANDLE {
        return state.decode_native_heap_value(value);
    }
    decode_native_value(value)
}

#[cfg(feature = "solution-native-baseline")]
pub(crate) fn decode_native_typed_value(
    value: VjValue,
    expected_type: crate::types::TypeId,
    state: &ExecutionState<'_>,
    program: &TypedCfgProgram<'_>,
) -> Result<RuntimeValue, RuntimeError> {
    if value.is_nullable_heap_handle_sentinel()
        && state.is_native_optional_heap_value(program, expected_type)
    {
        return Ok(RuntimeValue::Null);
    }
    if is_function_type(program, expected_type) {
        let decoded = decode_host_argument(value, state, program)?;
        if native_runtime_value_matches_function_type(program, state, &decoded, expected_type) {
            return Ok(decoded);
        }
        return Err(native_abi_error(
            "native function value does not match its checked signature",
        ));
    }
    if !is_native_unit_enum(program, expected_type) {
        return decode_host_argument(value, state, program);
    }
    let Some(discriminant) = value.as_integer() else {
        return Err(native_abi_error(
            "native unit-enum value is not an integer discriminant",
        ));
    };
    let variant = usize::try_from(discriminant)
        .ok()
        .filter(|variant| native_unit_enum_variant_is_valid(program, expected_type, *variant))
        .ok_or_else(|| native_abi_error("native unit-enum discriminant is invalid"))?;
    let declaration = native_unit_enum_declaration(program, expected_type)
        .ok_or_else(|| native_abi_error("native unit-enum type identity is invalid"))?;
    Ok(RuntimeValue::Enum {
        declaration,
        variant,
        payload: std::sync::Arc::from([]),
    })
}

#[cfg(feature = "solution-native-baseline")]
pub(crate) fn encode_native_typed_value(
    value: RuntimeValue,
    expected_type: crate::types::TypeId,
    state: &mut ExecutionState<'_>,
    program: &TypedCfgProgram<'_>,
) -> Result<VjValue, RuntimeError> {
    if is_native_unit_enum(program, expected_type) {
        return native_unit_enum_discriminant(program, &value, expected_type).map(VjValue::integer);
    }
    encode_host_result(value, state, program, expected_type)
}

#[cfg(feature = "solution-native-baseline")]
fn native_unit_enum_declaration(
    program: &TypedCfgProgram<'_>,
    ty: crate::types::TypeId,
) -> Option<DeclarationId> {
    match program.types().get(ty).ok()? {
        TypeKind::Nominal {
            declaration,
            arguments,
        } if arguments.is_empty() && is_native_unit_enum(program, ty) => Some(*declaration),
        _ => None,
    }
}

#[cfg(feature = "solution-native-baseline")]
fn native_unit_enum_variant_is_valid(
    program: &TypedCfgProgram<'_>,
    ty: crate::types::TypeId,
    variant: usize,
) -> bool {
    native_unit_enum_declaration(program, ty)
        .and_then(|declaration| native_enum_payload_counts(program, declaration))
        .and_then(|variants| variants.get(variant))
        == Some(&0)
}

#[cfg(feature = "solution-native-baseline")]
fn native_unit_enum_discriminant(
    program: &TypedCfgProgram<'_>,
    value: &RuntimeValue,
    expected_type: crate::types::TypeId,
) -> Result<i64, RuntimeError> {
    let declaration = native_unit_enum_declaration(program, expected_type)
        .ok_or_else(|| native_abi_error("native unit-enum type identity is invalid"))?;
    let RuntimeValue::Enum {
        declaration: actual,
        variant,
        payload,
    } = value
    else {
        return Err(native_abi_error("native value is not a unit enum"));
    };
    if *actual != declaration
        || !payload.is_empty()
        || native_enum_payload_counts(program, declaration)
            .and_then(|variants| variants.get(*variant))
            != Some(&0)
    {
        return Err(native_abi_error(
            "native unit-enum value does not match its checked type",
        ));
    }
    i64::try_from(*variant)
        .map_err(|_| native_abi_error("native unit-enum discriminant exceeds ABI range"))
}

#[cfg(feature = "solution-native-baseline")]
fn native_nominal_struct_fields(
    program: &TypedCfgProgram<'_>,
    ty: crate::types::TypeId,
) -> Option<Vec<crate::types::ExternalStructFieldLayout>> {
    program
        .types()
        .source_nominal_layouts()
        .find_map(|(layout_type, _, fields)| (layout_type == ty).then(|| fields.to_vec()))
        .or_else(|| {
            program
                .types()
                .external_nominal_layouts()
                .find_map(|(layout_type, layout)| match layout_type == ty {
                    true => match layout {
                        crate::types::ExternalNominalLayout::Struct(fields) => Some(fields.clone()),
                        crate::types::ExternalNominalLayout::Enum(_) => None,
                    },
                    false => None,
                })
        })
}

fn encode_host_result(
    value: RuntimeValue,
    state: &mut ExecutionState<'_>,
    program: &TypedCfgProgram<'_>,
    result_type: crate::types::TypeId,
) -> Result<VjValue, RuntimeError> {
    if is_function_type(program, result_type) {
        return match value {
            RuntimeValue::Function(declaration)
                if native_function_type_matches(program, result_type, declaration) =>
            {
                let module = u32::try_from(declaration.module.index())
                    .map_err(|_| native_abi_error("native function module index is invalid"))?;
                let item = u32::try_from(declaration.item_index)
                    .map_err(|_| native_abi_error("native function item index is invalid"))?;
                Ok(VjValue::function_id(module, item))
            }
            RuntimeValue::Closure(handle)
                if state.native_closure_matches_function_type(handle, result_type) =>
            {
                state
                    .encode_native_closure_reference(handle)
                    .and_then(|value| {
                        VjValue::native_closure_reference(value).ok_or_else(|| {
                            native_abi_error(
                                "closure handle cannot be represented as a callable identity",
                            )
                        })
                    })
            }
            _ => Err(native_abi_error(
                "native function value does not match its checked signature",
            )),
        };
    }
    if is_native_unit_enum(program, result_type) {
        return native_unit_enum_discriminant(program, &value, result_type).map(VjValue::integer);
    }
    // Optional heap values share the ABI handle of their payload. Encode the
    // non-null value using the checked payload type; null remains a null handle.
    let payload_type = state
        .native_optional_heap_inner_type(program, result_type)
        .unwrap_or(result_type);
    match value {
        RuntimeValue::Null if is_builtin(program, Some(result_type), BuiltinType::Void) => {
            Ok(VjValue::null())
        }
        RuntimeValue::Null
            if matches!(program.types().get(result_type), Ok(TypeKind::Optional(_))) =>
        {
            Ok(VjValue::null())
        }
        RuntimeValue::Task(task) if is_task_type(program, result_type) => {
            state.encode_native_task(task)
        }
        RuntimeValue::Integer(value) if is_native_optional_int(program, result_type) => {
            state.insert_native_optional_int(value)
        }
        RuntimeValue::Integer(value)
            if is_builtin(program, Some(payload_type), BuiltinType::Int) =>
        {
            Ok(VjValue::integer(value))
        }
        RuntimeValue::Boolean(value)
            if is_builtin(program, Some(payload_type), BuiltinType::Bool) =>
        {
            Ok(VjValue::boolean(value))
        }
        RuntimeValue::Float(value)
            if is_builtin(program, Some(payload_type), BuiltinType::Float) =>
        {
            Ok(VjValue::float64(value))
        }
        RuntimeValue::String(value)
            if is_builtin(program, Some(payload_type), BuiltinType::String) =>
        {
            state.intern_native_string(value)
        }
        RuntimeValue::Bytes(value)
            if is_builtin(program, Some(payload_type), BuiltinType::Bytes) =>
        {
            state.insert_native_bytes(value)
        }
        RuntimeValue::HttpRouteIndex(index)
            if matches!(
                program.types().get(payload_type),
                Ok(TypeKind::Nominal { declaration, arguments })
                    if *declaration == index.declaration() && arguments.is_empty()
            ) =>
        {
            state.insert_native_http_route_index(index)
        }
        #[cfg(feature = "solution-native-baseline")]
        RuntimeValue::Array(values)
            if matches!(program.types().get(payload_type), Ok(TypeKind::Array(_)))
                && native_runtime_value_matches_field_type(
                    state,
                    program,
                    &RuntimeValue::Array(values.clone()),
                    payload_type,
                ) =>
        {
            let Ok(TypeKind::Array(element_type)) = program.types().get(payload_type) else {
                unreachable!("array result type was checked above")
            };
            let element_type = *element_type;
            if is_native_struct_array(program, payload_type)
                && state.native_type_tag(element_type).is_some()
            {
                let encoded = values
                    .iter()
                    .cloned()
                    .map(|value| encode_host_result(value, state, program, element_type))
                    .collect::<Result<Vec<_>, _>>()?;
                state.create_native_value_array(element_type, encoded)
            } else {
                state.create_native_array(values.as_ref().clone())
            }
        }
        RuntimeValue::Struct {
            declaration,
            type_arguments,
            fields,
        } if native_runtime_value_matches_field_type(
            state,
            program,
            &RuntimeValue::Struct {
                declaration,
                type_arguments: type_arguments.clone(),
                fields: fields.clone(),
            },
            payload_type,
        ) =>
        {
            let field_layout = native_nominal_struct_fields(program, payload_type);
            if let Some(field_layout) = field_layout.filter(|layout| layout.len() == fields.len()) {
                let mut native_fields = Vec::with_capacity(field_layout.len());
                for layout in field_layout {
                    let Some((_, value)) = fields.iter().find(|(name, _)| *name == layout.name)
                    else {
                        return Err(native_abi_error(
                            "native host struct fields do not match their checked layout",
                        ));
                    };
                    native_fields.push(crate::native_values::NativeStructField {
                        name: layout.name,
                        ty: layout.ty,
                        value: encode_host_result(value.clone(), state, program, layout.ty)?,
                    });
                }
                state.create_native_struct_from_abi(payload_type, native_fields)
            } else {
                state.create_native_struct(
                    declaration,
                    type_arguments.iter().copied().collect(),
                    fields.iter().cloned().collect(),
                )
            }
        }
        RuntimeValue::Enum {
            declaration,
            variant,
            payload,
        } if matches!(
            program.types().get(payload_type),
            Ok(TypeKind::Nominal { declaration: actual, .. })
                if *actual == declaration
                    && program.enum_variant_payload_count(declaration, variant) == Some(payload.len())
        ) =>
        {
            state.create_native_enum(declaration, variant, payload.as_ref().to_vec())
        }
        value => {
            let actual_kind = match &value {
                RuntimeValue::Object(_) => "object",
                RuntimeValue::EnumConstructor { .. } => "enum constructor",
                RuntimeValue::Cell(_) => "cell",
                RuntimeValue::HostCallable(_) => "host callable",
                RuntimeValue::HttpRouteIndex(_) => "HTTP route index",
                RuntimeValue::Closure(_) => "closure",
                RuntimeValue::Function(_) => "function",
                RuntimeValue::Array(_) => "array",
                RuntimeValue::Struct { .. } => "struct",
                RuntimeValue::Enum { .. } => "enum",
                RuntimeValue::Task(_) => "task",
                RuntimeValue::Bytes(_) => "bytes",
                RuntimeValue::String(_) => "string",
                RuntimeValue::Integer(_) => "integer",
                RuntimeValue::Float(_) => "float",
                RuntimeValue::Boolean(_) => "boolean",
                RuntimeValue::Null => "null",
            };
            let expected_kind = program
                .types()
                .get(result_type)
                .map(|kind| format!("{kind:?}"))
                .unwrap_or_else(|_| "invalid type".to_owned());
            Err(native_abi_error(&format!(
                "native host result kind mismatch: got {actual_kind}, expected {expected_kind}"
            )))
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
pub(crate) fn encode_native_resume_value(
    state: &mut ExecutionState<'_>,
    value: RuntimeValue,
    expected_type: crate::types::TypeId,
    program: &TypedCfgProgram<'_>,
) -> Result<VjValue, RuntimeError> {
    encode_host_result(value, state, program, expected_type)
}

fn encode_native_value(value: RuntimeValue) -> Result<VjValue, RuntimeError> {
    match value {
        RuntimeValue::Null => Ok(VjValue::null()),
        RuntimeValue::Boolean(value) => Ok(VjValue::boolean(value)),
        RuntimeValue::Integer(value) => Ok(VjValue::integer(value)),
        RuntimeValue::Float(value) => Ok(VjValue::float64(value)),
        _ => Err(native_abi_error(
            "native continuation result uses an unsupported value kind",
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

fn native_failure_without_error(status: i32, diagnostic: String) -> RuntimeError {
    if status == NATIVE_LANGUAGE_THROW_STATUS {
        RuntimeError::global(RuntimeErrorKind::LanguageThrow)
    } else if status == NATIVE_CANCELLED_STATUS {
        RuntimeError::global(RuntimeErrorKind::Cancelled)
    } else {
        native_abi_error(&diagnostic)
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

/// Select checked records whose complete recursive layout contains only scalar
/// and managed-reference words and whose uses stay within proven typed-frame
/// boundaries. Ownership-bearing, tagged, or escaping values remain in the
/// runtime value store until their frame, root, and lifetime contracts are
/// implemented.
pub(crate) fn inline_scalar_record_values(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    layouts: &crate::native_frame_layout::NativeFrameLayoutRegistry,
    suspensions: &[CfgSuspensionLiveness],
) -> NativeInlineScalarRecordSelection {
    inline_scalar_record_values_with_calls(program, function, layouts, suspensions, &HashSet::new())
}

pub(crate) fn inline_scalar_record_values_with_calls(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    layouts: &crate::native_frame_layout::NativeFrameLayoutRegistry,
    suspensions: &[CfgSuspensionLiveness],
    frame_call_argument_uses: &HashSet<(CfgBlockId, usize, CfgValueId)>,
) -> NativeInlineScalarRecordSelection {
    inline_scalar_record_values_with_abi(
        program,
        function,
        layouts,
        suspensions,
        frame_call_argument_uses,
        &HashMap::new(),
        &HashSet::new(),
        &HashSet::new(),
        &[],
    )
}

fn inline_scalar_record_values_with_abi(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    layouts: &crate::native_frame_layout::NativeFrameLayoutRegistry,
    suspensions: &[CfgSuspensionLiveness],
    frame_call_argument_uses: &HashSet<(CfgBlockId, usize, CfgValueId)>,
    function_target_values: &HashMap<CfgValueId, Vec<DeclarationId>>,
    frame_return_values: &HashSet<CfgValueId>,
    frame_return_declarations: &HashSet<DeclarationId>,
    call_continuations: &[CfgCallContinuationLiveness],
) -> NativeInlineScalarRecordSelection {
    let mut record_roots = HashMap::new();
    let mut value_types = HashMap::new();
    let mut local_loads = HashMap::<CfgValueId, (LocalSlotId, CfgBlockId, usize)>::new();
    let mut local_stores = HashMap::<LocalSlotId, Vec<(CfgValueId, CfgBlockId, usize)>>::new();
    let mut projections = HashMap::<CfgValueId, Vec<(String, usize, crate::types::TypeId)>>::new();
    let mut struct_updates = Vec::new();
    let mut nested_constructor_values = Vec::<(CfgValueId, CfgValueId)>::new();
    let mut nested_projection_values = Vec::<(CfgValueId, CfgValueId)>::new();
    for block in &function.blocks {
        for (instruction_index, instruction) in block.instructions.iter().enumerate() {
            if let Some(result) = instruction.result {
                value_types.insert(result.id, result.ty);
            }
            if let (Some(result), CfgInstructionKind::MakeStruct { fields, .. }) =
                (instruction.result, &instruction.kind)
            {
                record_roots.insert(result.id, result.ty);
                if let Some(layout) = layouts.record(result.ty) {
                    for (_, index, value) in fields {
                        if layout.fields.get(*index).is_some_and(|field| {
                            field.type_id == value.ty
                                && matches!(
                                    field.shape,
                                    crate::native_frame_layout::NativeFrameValueShape::Record(_)
                                )
                                && layouts.is_inline_word_record(field.type_id)
                        }) {
                            nested_constructor_values.push((value.id, result.id));
                        }
                    }
                }
            }
            if let (
                Some(result),
                CfgInstructionKind::StructField {
                    receiver,
                    field_index,
                    ..
                },
            ) = (instruction.result, &instruction.kind)
                && layouts
                    .record(receiver.ty)
                    .and_then(|layout| layout.fields.get(*field_index))
                    .is_some_and(|field| {
                        field.type_id == result.ty
                            && matches!(
                                field.shape,
                                crate::native_frame_layout::NativeFrameValueShape::Record(_)
                            )
                            && layouts.is_inline_word_record(field.type_id)
                    })
            {
                record_roots.insert(result.id, result.ty);
                nested_projection_values.push((result.id, receiver.id));
            }
            if let (Some(result), CfgInstructionKind::Call { callee, .. }) =
                (instruction.result, &instruction.kind)
                && let Some([declaration]) =
                    function_target_values.get(&callee.id).map(Vec::as_slice)
                && frame_return_declarations.contains(declaration)
                && find_declaration(program, *declaration)
                    .is_some_and(|target| target.result == Some(result.ty) && !target.asynchronous)
            {
                record_roots.insert(result.id, result.ty);
            }
            if let (
                Some(result),
                CfgInstructionKind::StructReplace {
                    receiver,
                    name,
                    field_index,
                    field_type,
                    value,
                },
            ) = (instruction.result, &instruction.kind)
            {
                record_roots.insert(result.id, result.ty);
                if layouts
                    .record(receiver.ty)
                    .and_then(|layout| layout.fields.get(*field_index))
                    .is_some_and(|field| {
                        field.type_id == value.ty
                            && matches!(
                                field.shape,
                                crate::native_frame_layout::NativeFrameValueShape::Record(type_id)
                                    if type_id == value.ty
                                        && layouts.is_inline_word_record(type_id)
                            )
                    })
                {
                    nested_constructor_values.push((value.id, result.id));
                }
                struct_updates.push((
                    result.id,
                    receiver.id,
                    receiver.ty,
                    result.ty,
                    name.clone(),
                    *field_index,
                    *field_type,
                    value.ty,
                    value.id,
                ));
            }
            if let (Some(result), CfgInstructionKind::LoadLocal(slot)) =
                (instruction.result, &instruction.kind)
            {
                local_loads.insert(result.id, (*slot, block.id, instruction_index));
            }
            if let CfgInstructionKind::StoreLocal { slot, value } = &instruction.kind {
                local_stores.entry(*slot).or_default().push((
                    value.id,
                    block.id,
                    instruction_index,
                ));
            }
        }
    }

    let Some(entry_block) = function
        .blocks
        .iter()
        .find(|block| block.id == function.entry)
    else {
        return NativeInlineScalarRecordSelection::default();
    };
    let is_scalar_record = |type_id| layouts.is_scalar_record(type_id);
    let mut parameter_roots = HashMap::<LocalSlotId, CfgValueId>::new();
    for parameter in &function.parameters {
        let Some(slot) = function.slot_for_binding(parameter.binding) else {
            continue;
        };
        let tagged_projection_parameter = native_tagged_projection_parameter_supported(
            program,
            function,
            parameter.ty,
            layouts,
            function_target_values,
        );
        if tagged_projection_parameter
            && function.asynchronous
            && local_stores.get(&slot).is_some_and(|stores| !stores.is_empty())
        {
            continue;
        }
        if !is_scalar_record(parameter.ty)
            && !layouts.is_flat_inline_record(parameter.ty)
            && !tagged_projection_parameter
        {
            continue;
        }
        // A parameter's first use may be after a branch or loop, so do not
        // require its load to live in the entry block. Async parameters use
        // the same checked inline frame; continuation liveness spills each
        // reference word before suspension and restores it on resume.
        let Some(root) = function
            .blocks
            .iter()
            .flat_map(|block| &block.instructions)
            .find_map(|instruction| {
                let (Some(result), CfgInstructionKind::LoadLocal(load_slot)) =
                    (instruction.result, &instruction.kind)
                else {
                    return None;
                };
                (*load_slot == slot && result.ty == parameter.ty).then_some(result.id)
            })
        else {
            continue;
        };
        record_roots.insert(root, parameter.ty);
        parameter_roots.insert(slot, root);
    }

    let mut local_candidates = HashSet::<LocalSlotId>::new();
    let candidate_slots = local_stores
        .keys()
        .copied()
        .chain(parameter_roots.keys().copied())
        .collect::<HashSet<_>>();
    for slot in candidate_slots {
        let stores = local_stores.get(&slot).map(Vec::as_slice).unwrap_or(&[]);
        let is_parameter = parameter_roots.contains_key(&slot);
        if (stores.is_empty() && !is_parameter)
            || stores
                .iter()
                .any(|(_, store_block, _)| *store_block != function.entry)
        {
            continue;
        }
        let Some(local) = function.locals.iter().find(|local| local.slot == slot) else {
            continue;
        };
        if layouts.record(local.ty).is_none()
            || stores
                .iter()
                .any(|(value, _, _)| value_types.get(value) != Some(&local.ty))
        {
            continue;
        }
        let first_store_index = stores.iter().map(|(_, _, index)| *index).min();
        let loads_are_dominated = local_loads.values().all(|(loaded_slot, block, index)| {
            loaded_slot != &slot
                || is_parameter
                || first_store_index.is_some_and(|first_store_index| {
                    (*block == function.entry && *index > first_store_index)
                        // Every non-entry store was rejected above. All stores
                        // in the entry block execute before control can enter
                        // another block, so an off-entry load observes the
                        // final assignment generation even when projected
                        // updates emitted more than one entry-block store.
                        || *block != function.entry
                })
        });
        if loads_are_dominated {
            local_candidates.insert(slot);
        }
    }

    let mut local_records = HashMap::<LocalSlotId, CfgValueId>::new();
    let mut origins = record_roots
        .keys()
        .copied()
        .map(|value| (value, value))
        .collect::<HashMap<_, _>>();
    let mut current_local_roots = parameter_roots.clone();
    let mut local_slot_roots = parameter_roots
        .iter()
        .map(|(slot, root)| (*slot, HashSet::from([*root])))
        .collect::<HashMap<_, _>>();
    let mut invalid_local_slots = HashSet::<LocalSlotId>::new();
    for (instruction_index, instruction) in entry_block.instructions.iter().enumerate() {
        if let (Some(result), CfgInstructionKind::LoadLocal(slot)) =
            (instruction.result, &instruction.kind)
            && local_candidates.contains(slot)
        {
            if let Some(root) = current_local_roots.get(slot).copied() {
                origins.insert(result.id, root);
                local_slot_roots.entry(*slot).or_default().insert(root);
            } else {
                invalid_local_slots.insert(*slot);
            }
        }
        if let CfgInstructionKind::StoreLocal { slot, value } = &instruction.kind
            && local_candidates.contains(slot)
        {
            if let Some(root) = origins.get(&value.id).copied() {
                current_local_roots.insert(*slot, root);
                local_records.insert(*slot, root);
                local_slot_roots.entry(*slot).or_default().insert(root);
            } else {
                invalid_local_slots.insert(*slot);
            }
        }
        let _ = instruction_index;
    }
    for (value, (slot, block, _)) in &local_loads {
        if *block != function.entry
            && local_candidates.contains(slot)
            && let Some(root) = current_local_roots.get(slot).copied()
        {
            origins.insert(*value, root);
            local_slot_roots.entry(*slot).or_default().insert(root);
        }
    }
    let mut local_slot_edges = Vec::new();
    for roots in local_slot_roots.values() {
        if let Some(first) = roots.iter().next().copied() {
            local_slot_edges.extend(
                roots
                    .iter()
                    .copied()
                    .filter(|root| *root != first)
                    .map(|root| (first, root)),
            );
        }
    }

    let phi_nodes = function
        .blocks
        .iter()
        .flat_map(|block| &block.instructions)
        .filter_map(
            |instruction| match (&instruction.result, &instruction.kind) {
                (Some(result), CfgInstructionKind::Phi(inputs)) => {
                    Some((result.id, result.ty, inputs))
                }
                _ => None,
            },
        )
        .collect::<Vec<_>>();
    let mut phi_origins = HashMap::<CfgValueId, HashSet<CfgValueId>>::new();
    loop {
        let mut changed = false;
        for (result, result_type, inputs) in &phi_nodes {
            if inputs.is_empty() {
                continue;
            }
            let mut roots = HashSet::new();
            let all_inputs_are_inline_records = inputs.iter().all(|input| {
                if input.value.ty != *result_type {
                    return false;
                }
                if let Some(input_roots) = phi_origins.get(&input.value.id) {
                    roots.extend(input_roots.iter().copied());
                    true
                } else if let Some(root) = origins.get(&input.value.id) {
                    roots.insert(*root);
                    true
                } else {
                    false
                }
            });
            if all_inputs_are_inline_records && !roots.is_empty() {
                let entry = phi_origins.entry(*result).or_default();
                let previous_len = entry.len();
                entry.extend(roots);
                changed |= entry.len() != previous_len;
            }
        }
        if !changed {
            break;
        }
    }
    let roots_for_value = |value: CfgValueId| {
        phi_origins.get(&value).cloned().or_else(|| {
            origins
                .get(&value)
                .copied()
                .map(|root| HashSet::from([root]))
        })
    };
    let parameter_owner_roots = parameter_roots
        .iter()
        .filter_map(|(slot, root)| {
            let ty = function
                .parameters
                .iter()
                .find(|parameter| function.slot_for_binding(parameter.binding) == Some(*slot))?
                .ty;
            Some((*root, (*slot, ty)))
        })
        .collect::<HashMap<_, _>>();
    let mut nested_record_edges = Vec::new();
    let mut nested_frame_roots = HashSet::new();
    let mut nested_frame_parents = HashMap::<CfgValueId, HashSet<CfgValueId>>::new();
    for (nested, parent) in nested_constructor_values
        .iter()
        .chain(nested_projection_values.iter())
    {
        let nested_roots = roots_for_value(*nested).unwrap_or_default();
        let parent_roots = roots_for_value(*parent).unwrap_or_default();
        nested_frame_roots.extend(nested_roots.iter().copied());
        for nested_root in nested_roots {
            nested_frame_parents
                .entry(nested_root)
                .or_default()
                .extend(parent_roots.iter().copied());
            for parent_root in &parent_roots {
                nested_record_edges.push((nested_root, *parent_root));
            }
        }
    }
    let frame_argument_roots = frame_call_argument_uses
        .iter()
        .filter_map(|(_, _, value)| roots_for_value(*value))
        .flatten()
        .collect::<HashSet<_>>();
    let frame_return_roots = frame_return_values
        .iter()
        .filter_map(|value| roots_for_value(*value))
        .flatten()
        .collect::<HashSet<_>>();

    let mut invalid_uses = HashSet::new();
    for slot in &invalid_local_slots {
        if let Some(roots) = local_slot_roots.get(slot) {
            invalid_uses.extend(roots.iter().copied());
        }
    }
    let mut update_edges = Vec::new();
    for (
        result,
        receiver,
        receiver_type,
        result_type,
        name,
        index,
        field_type,
        value_type,
        replacement,
    ) in &struct_updates
    {
        let receiver_roots = roots_for_value(*receiver);
        let inline_layout_is_flat = layouts.is_inline_word_record(*receiver_type);
        let field_matches_layout = layouts
            .record(*receiver_type)
            .and_then(|layout| layout.fields.get(*index))
            .is_some_and(|field| {
                field.name == *name
                    && field.index == *index
                    && field.type_id == *field_type
                    && *value_type == *field_type
                    && match field.shape {
                        crate::native_frame_layout::NativeFrameValueShape::Scalar => matches!(
                            program.types().get(*field_type),
                            Ok(TypeKind::Builtin(
                                BuiltinType::Int | BuiltinType::Float | BuiltinType::Bool
                            ))
                        ),
                        crate::native_frame_layout::NativeFrameValueShape::Reference => true,
                        crate::native_frame_layout::NativeFrameValueShape::Record(type_id) => {
                            type_id == *field_type
                                && layouts.is_inline_word_record(type_id)
                                && roots_for_value(*replacement).is_some()
                        }
                        _ => false,
                    }
            });
        let valid_update = receiver_type == result_type
            && record_roots.contains_key(result)
            && inline_layout_is_flat
            && field_matches_layout;
        match receiver_roots {
            Some(roots) if valid_update && roots.len() == 1 => {
                update_edges.push((
                    roots.iter().next().copied().expect("single record origin"),
                    *result,
                ));
            }
            Some(roots) => {
                invalid_uses.extend(roots);
                invalid_uses.insert(*result);
            }
            None => {
                invalid_uses.insert(*result);
            }
        }
    }

    let mut struct_set_ops =
        HashMap::<LocalSlotId, Vec<(CfgBlockId, usize, String, usize, crate::types::TypeId)>>::new(
        );
    for block in &function.blocks {
        for (instruction_index, instruction) in block.instructions.iter().enumerate() {
            if let CfgInstructionKind::StructSet {
                slot,
                name,
                field_index,
                value,
            } = &instruction.kind
            {
                struct_set_ops.entry(*slot).or_default().push((
                    block.id,
                    instruction_index,
                    name.clone(),
                    *field_index,
                    value.ty,
                ));
            }
        }
    }
    let mut inline_struct_set_slots = HashSet::new();
    for (slot, updates) in &struct_set_ops {
        let stores = local_stores.get(slot).map(Vec::as_slice).unwrap_or(&[]);
        let Some(root) = local_records.get(slot).copied() else {
            continue;
        };
        let Some(local) = function.locals.iter().find(|local| local.slot == *slot) else {
            continue;
        };
        let shared_capture = function.captures.iter().any(|capture| {
            capture.mode == crate::typed_hir::CaptureMode::SharedCell
                && function.slot_for_binding(capture.binding) == Some(*slot)
        });
        let owned_only_by_slot = local_slot_roots
            .iter()
            .filter(|(other_slot, roots)| *other_slot != slot && roots.contains(&root))
            .next()
            .is_none();
        let Some(first_update_index) = updates
            .iter()
            .filter(|(block, _, _, _, _)| *block == function.entry)
            .map(|(_, index, _, _, _)| *index)
            .min()
        else {
            continue;
        };
        let loads_follow_update = local_loads.values().all(|(loaded_slot, block, index)| {
            loaded_slot != slot
                || (*block == function.entry && *index > first_update_index)
                || *block != function.entry
        });
        let layout_is_flat = layouts.is_flat_inline_record(local.ty);
        let update_contracts_match =
            updates
                .iter()
                .all(|(block, _, name, field_index, value_type)| {
                    *block == function.entry
                        && layouts.record(local.ty).is_some_and(|layout| {
                            layout.fields.get(*field_index).is_some_and(|field| {
                                field.name == *name
                            && field.index == *field_index
                            && field.type_id == *value_type
                            && match field.shape {
                                crate::native_frame_layout::NativeFrameValueShape::Scalar => {
                                    matches!(
                                        program.types().get(*value_type),
                                        Ok(TypeKind::Builtin(
                                            BuiltinType::Int
                                                | BuiltinType::Float
                                                | BuiltinType::Bool
                                        ))
                                    )
                                }
                                crate::native_frame_layout::NativeFrameValueShape::Reference => {
                                    true
                                }
                                _ => false,
                            }
                            })
                        })
                });
        if !shared_capture
            && owned_only_by_slot
            && stores.len() == 1
            && stores[0].1 == function.entry
            && root == stores[0].0
            && layout_is_flat
            && loads_follow_update
            && update_contracts_match
        {
            inline_struct_set_slots.insert(*slot);
        }
    }

    for block in &function.blocks {
        for (instruction_index, instruction) in block.instructions.iter().enumerate() {
            if let CfgInstructionKind::Phi(inputs) = &instruction.kind {
                let phi_is_inline = instruction
                    .result
                    .is_some_and(|result| phi_origins.contains_key(&result.id));
                if !phi_is_inline {
                    for input in inputs {
                        if let Some(roots) = roots_for_value(input.value.id) {
                            invalid_uses.extend(roots);
                        }
                    }
                }
                continue;
            }
            if matches!(&instruction.kind, CfgInstructionKind::StructReplace { .. }) {
                continue;
            }
            let (_, used_values) = instruction_uses(&instruction.kind);
            for value in used_values {
                let allowed_local_store = matches!(
                    &instruction.kind,
                    CfgInstructionKind::StoreLocal { slot, value: stored }
                        if stored.id == value.id
                            && local_candidates.contains(slot)
                            && origins.contains_key(&value.id)
                );
                let allowed_frame_call =
                    frame_call_argument_uses.contains(&(block.id, instruction_index, value.id));
                let allowed_owner_call = match &instruction.kind {
                    CfgInstructionKind::Call { callee, arguments } => {
                        let targets_are_async = function_target_values
                            .get(&callee.id)
                            .is_some_and(|targets| {
                                !targets.is_empty()
                                    && targets.iter().all(|target| {
                                        find_declaration(program, *target)
                                            .is_some_and(|target| target.asynchronous)
                                    })
                            });
                        let is_argument = arguments
                            .iter()
                            .any(|argument| argument.value.id == value.id);
                        function.asynchronous
                            && targets_are_async
                            && is_argument
                            && roots_for_value(value.id).is_some_and(|roots| {
                                roots.len() == 1
                                    && roots.iter().next().is_some_and(|root| {
                                        parameter_owner_roots
                                            .get(root)
                                            .is_some_and(|(slot, ty)| {
                                                value_types.get(&value.id) == Some(ty)
                                                    && local_stores
                                                        .get(slot)
                                                        .is_none_or(Vec::is_empty)
                                            })
                                    })
                            })
                    }
                    _ => false,
                };
                let allowed_nested_constructor =
                    matches!(&instruction.kind, CfgInstructionKind::MakeStruct { .. })
                        && instruction.result.is_some_and(|parent| {
                            nested_constructor_values
                                .iter()
                                .any(|(nested, nested_parent)| {
                                    *nested == value.id && *nested_parent == parent.id
                                })
                        });
                if let CfgInstructionKind::StructField {
                    receiver,
                    name,
                    field_index,
                } = &instruction.kind
                    && receiver.id == value.id
                {
                    if let Some(roots) = roots_for_value(value.id) {
                        for root in roots {
                            projections.entry(root).or_default().push((
                                name.clone(),
                                *field_index,
                                instruction.result.map_or(value.ty, |result| result.ty),
                            ));
                        }
                    }
                } else if !allowed_local_store
                    && !allowed_frame_call
                    && !allowed_owner_call
                    && !allowed_nested_constructor
                {
                    if let Some(roots) = roots_for_value(value.id) {
                        invalid_uses.extend(roots);
                    }
                }
            }
        }
        let allowed_frame_return = matches!(
            &block.terminator,
            CfgTerminator::Return(Some(value)) if frame_return_values.contains(&value.id)
        );
        let (_, used_values) = terminator_uses(&block.terminator);
        if !allowed_frame_return {
            invalid_uses.extend(
                used_values
                    .into_iter()
                    .filter_map(|value| roots_for_value(value.id))
                    .flatten(),
            );
        }
        for instruction in &block.instructions {
            let mutated_slot = match &instruction.kind {
                CfgInstructionKind::ArrayAppend { slot, .. }
                | CfgInstructionKind::ArraySet { slot, .. }
                | CfgInstructionKind::StructSet { slot, .. } => Some(*slot),
                _ => None,
            };
            if let Some(origin) = mutated_slot.and_then(|slot| local_records.get(&slot)) {
                let inline_frame_update = matches!(
                    &instruction.kind,
                    CfgInstructionKind::StructSet { slot, .. }
                        if inline_struct_set_slots.contains(slot)
                );
                if !inline_frame_update {
                    invalid_uses.insert(*origin);
                }
            }
            if let Some(roots) = mutated_slot.and_then(|slot| local_slot_roots.get(&slot)) {
                let inline_frame_update = matches!(
                    &instruction.kind,
                    CfgInstructionKind::StructSet { slot, .. }
                        if inline_struct_set_slots.contains(slot)
                );
                if !inline_frame_update {
                    invalid_uses.extend(roots.iter().copied());
                }
            }
            if let CfgInstructionKind::MakeClosure { captures, .. } = &instruction.kind {
                invalid_uses.extend(
                    captures
                        .iter()
                        .filter_map(|capture| local_slot_roots.get(&capture.slot))
                        .flat_map(|roots| roots.iter().copied()),
                );
            }
        }
    }

    for suspension in suspensions {
        for value in &suspension.live_values {
            if let Some(roots) = phi_origins.get(&value.id)
                && roots.len() > 1
            {
                invalid_uses.extend(roots.iter().copied());
            }
        }
        for slot in &suspension.live_slots {
            if let Some(roots) = local_slot_roots.get(slot)
                && roots.len() > 1
            {
                invalid_uses.extend(roots.iter().copied());
            }
        }
    }
    for continuation in call_continuations {
        for value in &continuation.live_values {
            if let Some(roots) = phi_origins.get(&value.id)
                && roots.len() > 1
            {
                invalid_uses.extend(roots.iter().copied());
            }
        }
        for local in &continuation.live_slots {
            if let Some(roots) = local_slot_roots.get(&local.slot)
                && roots.len() > 1
            {
                invalid_uses.extend(roots.iter().copied());
            }
        }
    }

    loop {
        let mut changed = false;
        for roots in phi_origins.values() {
            if roots.iter().any(|root| invalid_uses.contains(root)) {
                for root in roots {
                    changed |= invalid_uses.insert(*root);
                }
            }
        }
        for (source, result) in &update_edges {
            if invalid_uses.contains(source) {
                changed |= invalid_uses.insert(*result);
            }
            if invalid_uses.contains(result) {
                changed |= invalid_uses.insert(*source);
            }
        }
        for (left, right) in &local_slot_edges {
            if invalid_uses.contains(left) {
                changed |= invalid_uses.insert(*right);
            }
            if invalid_uses.contains(right) {
                changed |= invalid_uses.insert(*left);
            }
        }
        for (nested, parent) in &nested_record_edges {
            if invalid_uses.contains(nested) {
                changed |= invalid_uses.insert(*parent);
            }
            if invalid_uses.contains(parent) {
                changed |= invalid_uses.insert(*nested);
            }
        }
        if !changed {
            break;
        }
    }

    let mut selected_roots = record_roots
        .into_iter()
        .filter_map(|(value_id, type_id)| {
            if invalid_uses.contains(&value_id) {
                return None;
            }
            let layout = layouts.record(type_id)?;
            let projected_fields = projections.get(&value_id).map(Vec::as_slice).unwrap_or(&[]);
            let is_frame_parameter = parameter_roots.values().any(|root| *root == value_id);
            let tagged_projection_parameter = is_frame_parameter
                && native_tagged_projection_parameter_supported(
                    program,
                    function,
                    type_id,
                    layouts,
                    function_target_values,
                );
            let is_reference_record = !layouts.is_scalar_record(type_id);
            if (projected_fields.is_empty()
                && !frame_argument_roots.contains(&value_id)
                && !frame_return_roots.contains(&value_id))
                || layout.word_kinds.is_empty()
                || (is_reference_record
                    && !layouts.is_inline_word_record(type_id)
                    && !tagged_projection_parameter)
                || layout.word_kinds.iter().any(|kind| {
                    !matches!(
                        kind,
                        crate::native_frame_layout::NativeFrameWordKind::Scalar
                            | crate::native_frame_layout::NativeFrameWordKind::Reference
                            | crate::native_frame_layout::NativeFrameWordKind::TaggedHeader
                            | crate::native_frame_layout::NativeFrameWordKind::TaggedPayload
                    )
                })
                || layout.fields.iter().any(|field| match field.shape {
                    crate::native_frame_layout::NativeFrameValueShape::Scalar => !matches!(
                        program.types().get(field.type_id),
                        Ok(TypeKind::Builtin(
                            BuiltinType::Int | BuiltinType::Float | BuiltinType::Bool
                        ))
                    ),
                    crate::native_frame_layout::NativeFrameValueShape::Reference => false,
                    crate::native_frame_layout::NativeFrameValueShape::Tagged => {
                        !tagged_projection_parameter
                            || !is_native_optional_string(program, field.type_id)
                    }
                    crate::native_frame_layout::NativeFrameValueShape::Record(type_id) => {
                        type_id != field.type_id || !layouts.is_inline_word_record(type_id)
                    }
                })
                || projected_fields
                    .iter()
                    .any(|(name, index, projected_type)| {
                        layout.fields.get(*index).is_none_or(|field| {
                            field.name != *name
                                || field.index != *index
                                || field.type_id != *projected_type
                                || !(matches!(
                                    field.shape,
                                    crate::native_frame_layout::NativeFrameValueShape::Scalar
                                ) && matches!(
                                    program.types().get(*projected_type),
                                    Ok(TypeKind::Builtin(
                                        BuiltinType::Int | BuiltinType::Float | BuiltinType::Bool
                                    ))
                                ) || matches!(
                                    field.shape,
                                    crate::native_frame_layout::NativeFrameValueShape::Reference
                                ) || matches!(
                                    field.shape,
                                    crate::native_frame_layout::NativeFrameValueShape::Record(
                                        type_id
                                    ) if type_id == *projected_type
                                        && layouts.is_inline_word_record(type_id)
                                ) || (tagged_projection_parameter
                                    && matches!(
                                        field.shape,
                                        crate::native_frame_layout::NativeFrameValueShape::Tagged
                                    )
                                    && is_native_optional_string(program, *projected_type)))
                        })
                    })
            {
                return None;
            }
            Some(value_id)
        })
        .collect::<HashSet<_>>();
    loop {
        let mut changed = false;
        for (source, result) in &update_edges {
            if selected_roots.contains(source) {
                changed |= selected_roots.insert(*result);
            }
            if selected_roots.contains(result) {
                changed |= selected_roots.insert(*source);
            }
        }
        for (nested, parent) in &nested_record_edges {
            let parents = nested_frame_parents.get(nested);
            if parents.is_some_and(|parents| {
                !parents.is_empty() && parents.iter().all(|parent| selected_roots.contains(parent))
            }) && !invalid_uses.contains(nested)
                && selected_roots.contains(parent)
            {
                changed |= selected_roots.insert(*nested);
            }
        }
        for nested in &nested_frame_roots {
            let parents = nested_frame_parents.get(nested);
            if selected_roots.contains(nested)
                && !parents.is_some_and(|parents| {
                    !parents.is_empty()
                        && parents.iter().all(|parent| selected_roots.contains(parent))
                })
            {
                changed |= selected_roots.remove(nested);
            }
        }
        if !changed {
            break;
        }
    }
    let mut locals = local_records
        .into_iter()
        .filter(|(_, origin)| selected_roots.contains(origin))
        .collect::<HashMap<_, _>>();
    locals.extend(
        parameter_roots
            .iter()
            .filter(|(_, root)| selected_roots.contains(root))
            .map(|(slot, root)| (*slot, *root)),
    );
    let mut selected_values = selected_roots.clone();
    let mut selected_origins = selected_roots
        .iter()
        .copied()
        .map(|value| (value, value))
        .collect::<HashMap<_, _>>();
    for (value, (slot, _, _)) in local_loads {
        if let Some(origin) = origins.get(&value).copied()
            && selected_roots.contains(&origin)
            && local_candidates.contains(&slot)
        {
            selected_values.insert(value);
            selected_origins.insert(value, origin);
        }
    }
    for (value, roots) in phi_origins {
        if !roots.is_empty() && roots.iter().all(|root| selected_roots.contains(root)) {
            selected_values.insert(value);
            if roots.len() == 1
                && let Some(root) = roots.iter().next().copied()
            {
                selected_origins.insert(value, root);
            }
        }
    }
    NativeInlineScalarRecordSelection {
        values: selected_values,
        origins: selected_origins,
        locals,
        parameter_roots: parameter_roots
            .into_iter()
            .filter(|(_, root)| selected_roots.contains(root))
            .collect(),
    }
}

pub(crate) fn native_frame_parameter_indices(
    program: &TypedCfgProgram<'_>,
    reachable: &[&TypedCfgFunction],
    entry_declaration: DeclarationId,
    dynamic_call_targets: &HashSet<DeclarationId>,
    layouts: &crate::native_frame_layout::NativeFrameLayoutRegistry,
    function_targets_by_declaration: &HashMap<
        DeclarationId,
        HashMap<CfgValueId, Vec<DeclarationId>>,
    >,
) -> HashMap<DeclarationId, HashSet<usize>> {
    let mut result = HashMap::new();
    for function in reachable {
        let Some(declaration) = native_function_identity(function) else {
            continue;
        };
        if declaration == entry_declaration
            || function.asynchronous
            || dynamic_call_targets.contains(&declaration)
        {
            continue;
        }
        let selection = inline_scalar_record_values(program, function, layouts, &[]);
        let parameter_indices = function
            .parameters
            .iter()
            .enumerate()
            .filter_map(|(index, parameter)| {
                function
                    .slot_for_binding(parameter.binding)
                    .filter(|slot| selection.parameter_roots.contains_key(slot))
                    .map(|_| index)
            })
            .collect::<HashSet<_>>();
        if !parameter_indices.is_empty() {
            result.insert(declaration, parameter_indices);
        }
    }
    loop {
        let mut changed = false;
        for function in reachable {
            let Some(declaration) = native_function_identity(function) else {
                continue;
            };
            if declaration == entry_declaration
                || function.asynchronous
                || dynamic_call_targets.contains(&declaration)
            {
                continue;
            }
            let empty_targets = HashMap::new();
            let function_targets = function_targets_by_declaration
                .get(&declaration)
                .unwrap_or(&empty_targets);
            let call_argument_uses =
                native_frame_call_argument_uses(program, function, function_targets, &result);
            let selection = inline_scalar_record_values_with_calls(
                program,
                function,
                layouts,
                &[],
                &call_argument_uses,
            );
            let parameter_indices = function
                .parameters
                .iter()
                .enumerate()
                .filter_map(|(index, parameter)| {
                    function
                        .slot_for_binding(parameter.binding)
                        .filter(|slot| selection.parameter_roots.contains_key(slot))
                        .map(|_| index)
                })
                .collect::<HashSet<_>>();
            if !parameter_indices.is_empty() {
                let entry = result.entry(declaration).or_default();
                let previous_len = entry.len();
                entry.extend(parameter_indices);
                changed |= entry.len() != previous_len;
            }
        }
        if !changed {
            break;
        }
    }
    result
}

pub(crate) fn native_frame_return_declarations(
    program: &TypedCfgProgram<'_>,
    reachable: &[&TypedCfgFunction],
    entry_declaration: DeclarationId,
    dynamic_call_targets: &HashSet<DeclarationId>,
    layouts: &crate::native_frame_layout::NativeFrameLayoutRegistry,
    callable_facts: &ProgramFunctionTargets,
    frame_parameters_by_declaration: &HashMap<DeclarationId, HashSet<usize>>,
) -> HashSet<DeclarationId> {
    let has_inline_frame_layout = |type_id| layouts.is_inline_word_record(type_id);
    let mut candidates = reachable
        .iter()
        .filter_map(|function| {
            let declaration = native_function_identity(function)?;
            let result_type = function.result?;
            let has_return = function
                .blocks
                .iter()
                .any(|block| matches!(&block.terminator, CfgTerminator::Return(Some(_))));
            let returns_match = function.blocks.iter().all(|block| match &block.terminator {
                CfgTerminator::Return(Some(value)) => value.ty == result_type,
                CfgTerminator::Return(None) => false,
                _ => true,
            });
            (!function.asynchronous
                && declaration != entry_declaration
                && !dynamic_call_targets.contains(&declaration)
                && has_return
                && returns_match
                && has_inline_frame_layout(result_type))
            .then_some(declaration)
        })
        .collect::<HashSet<_>>();

    loop {
        let mut rejected = HashSet::new();
        for function in reachable {
            let Some(declaration) = native_function_identity(function) else {
                continue;
            };
            let empty_targets = HashMap::new();
            let function_targets = callable_facts.get(&declaration).unwrap_or(&empty_targets);
            let frame_call_uses = native_frame_call_argument_uses(
                program,
                function,
                function_targets,
                frame_parameters_by_declaration,
            );
            let frame_return_values = if candidates.contains(&declaration) {
                function
                    .blocks
                    .iter()
                    .filter_map(|block| match &block.terminator {
                        CfgTerminator::Return(Some(value)) => Some(value.id),
                        _ => None,
                    })
                    .collect()
            } else {
                HashSet::new()
            };
            let selection = inline_scalar_record_values_with_abi(
                program,
                function,
                layouts,
                &[],
                &frame_call_uses,
                function_targets,
                &frame_return_values,
                &candidates,
                &[],
            );
            if candidates.contains(&declaration)
                && !frame_return_values
                    .iter()
                    .all(|value| selection.values.contains(value))
            {
                rejected.insert(declaration);
            }
            for block in &function.blocks {
                for instruction in &block.instructions {
                    let (Some(result), CfgInstructionKind::Call { callee, .. }) =
                        (instruction.result, &instruction.kind)
                    else {
                        continue;
                    };
                    let Some([target]) = function_targets.get(&callee.id).map(Vec::as_slice) else {
                        continue;
                    };
                    if candidates.contains(target) && !selection.values.contains(&result.id) {
                        rejected.insert(*target);
                    }
                }
            }
        }
        if rejected.is_empty() {
            break;
        }
        candidates.retain(|declaration| !rejected.contains(declaration));
    }
    candidates
}

pub(crate) fn native_frame_call_argument_uses(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    function_targets: &HashMap<CfgValueId, Vec<DeclarationId>>,
    frame_parameters_by_declaration: &HashMap<DeclarationId, HashSet<usize>>,
) -> HashSet<(CfgBlockId, usize, CfgValueId)> {
    let mut uses = HashSet::new();
    for block in &function.blocks {
        for (instruction_index, instruction) in block.instructions.iter().enumerate() {
            let CfgInstructionKind::Call { callee, arguments } = &instruction.kind else {
                continue;
            };
            let Some([declaration]) = function_targets.get(&callee.id).map(Vec::as_slice) else {
                continue;
            };
            let Some(indices) = frame_parameters_by_declaration.get(declaration) else {
                continue;
            };
            let Some(target) = find_declaration(program, *declaration) else {
                continue;
            };
            if target.asynchronous {
                continue;
            }
            let frame_argument_positions = indices
                .iter()
                .filter_map(|index| {
                    let (Some(argument), Some(parameter)) =
                        (arguments.get(*index), target.parameters.get(*index))
                    else {
                        return None;
                    };
                    (argument.value.ty == parameter.ty).then_some(*index)
                })
                .collect::<HashSet<_>>();
            for index in &frame_argument_positions {
                uses.insert((block.id, instruction_index, arguments[*index].value.id));
            }
        }
    }
    uses
}

fn lower_function(
    program: &TypedCfgProgram<'_>,
    frame_layouts: &crate::native_frame_layout::NativeFrameLayoutRegistry,
    function: &TypedCfgFunction,
    output: &mut Function,
    builder_context: &mut FunctionBuilderContext,
    frontend_config: cranelift_codegen::isa::TargetFrontendConfig,
    pointer_type: types::Type,
    module: &mut JITModule,
    function_ids: &HashMap<DeclarationId, FuncId>,
    host_call_id: FuncId,
    string_literal_id: FuncId,
    string_concat_id: FuncId,
    integer_division_id: FuncId,
    optional_int_unwrap_id: FuncId,
    optional_int_wrap_id: FuncId,
    string_compare_id: FuncId,
    int_array_literal_id: FuncId,
    int_array_index_id: FuncId,
    string_array_literal_id: FuncId,
    string_array_index_id: FuncId,
    array_length_id: FuncId,
    value_array_literal_id: FuncId,
    value_array_index_id: FuncId,
    struct_literal_id: FuncId,
    struct_field_id: FuncId,
    struct_fields_id: FuncId,
    struct_set_id: FuncId,
    enum_construct_id: FuncId,
    enum_tag_id: FuncId,
    enum_payload_id: FuncId,
    struct_array_literal_id: FuncId,
    struct_array_index_id: FuncId,
    array_append_id: FuncId,
    array_set_id: FuncId,
    closure_create_id: FuncId,
    closure_captures_id: FuncId,
    closure_target_id: FuncId,
    cell_create_id: FuncId,
    cell_load_id: FuncId,
    cell_store_id: FuncId,
    global_load_id: FuncId,
    global_store_id: FuncId,
    frame_enter_id: FuncId,
    frame_leave_id: FuncId,
    suspend_id: FuncId,
    resume_value_id: FuncId,
    create_task_id: FuncId,
    suspensions: &[CfgSuspensionLiveness],
    call_continuations: &[CfgCallContinuationLiveness],
    safepoints: &[CfgSafepointLiveness],
    terminator_safepoints: &[CfgSafepointLiveness],
    frame_plan: &NativeFunctionFramePlan,
    function_target_values: &HashMap<CfgValueId, Vec<DeclarationId>>,
    native_frame_parameter_indices: &HashSet<usize>,
    native_frame_parameters_by_declaration: &HashMap<DeclarationId, HashSet<usize>>,
    native_frame_return_declarations: &HashSet<DeclarationId>,
    native_activation_declarations: &HashSet<DeclarationId>,
) -> Result<(), NativeCompileError> {
    let inline_record_selection = &frame_plan.inline_records;
    let continuation_layout = &frame_plan.continuation;
    let rematerialized_parameters = &frame_plan.rematerialized_parameters;
    #[cfg(not(feature = "solution-native-baseline"))]
    let _ = (
        string_literal_id,
        string_concat_id,
        integer_division_id,
        optional_int_unwrap_id,
        optional_int_wrap_id,
        string_compare_id,
        cell_create_id,
        cell_load_id,
        cell_store_id,
        struct_set_id,
    );
    let fail =
        |span, message: &str| NativeCompileError::new(function.module, span, message.to_owned());
    let native_frame_return = native_function_identity(function)
        .is_some_and(|declaration| native_frame_return_declarations.contains(&declaration));
    for block in &function.blocks {
        for instruction in &block.instructions {
            if let CfgInstructionKind::MakeStruct { fields, .. } = &instruction.kind
                && fields.iter().any(|(_, _, value)| {
                    is_function_type(program, value.ty)
                        && !function_target_values
                            .get(&value.id)
                            .is_some_and(|targets| !targets.is_empty())
                })
            {
                return Err(fail(
                    Some(instruction.source),
                    "native baseline requires checked callable targets for function-valued nominal struct fields",
                ));
            }
        }
    }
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
    let call_resume_blocks = call_continuations
        .iter()
        .map(|continuation| {
            (
                (continuation.block, continuation.instruction_index),
                builder.create_block(),
            )
        })
        .collect::<HashMap<_, _>>();

    let inline_scalar_records = &inline_record_selection.values;
    let mut inline_scalar_record_slots = HashMap::with_capacity(inline_scalar_records.len());
    for block in &function.blocks {
        for instruction in &block.instructions {
            let Some(result) = instruction.result else {
                continue;
            };
            let is_parameter_root = matches!(
                &instruction.kind,
                CfgInstructionKind::LoadLocal(slot)
                    if inline_record_selection.parameter_roots.get(slot) == Some(&result.id)
            );
            let is_frame_parameter = is_parameter_root
                && function.parameters.iter().enumerate().any(|(index, parameter)| {
                    function
                        .slot_for_binding(parameter.binding)
                        .is_some_and(|slot| {
                            matches!(&instruction.kind, CfgInstructionKind::LoadLocal(root_slot) if *root_slot == slot)
                                && native_frame_parameter_indices.contains(&index)
                        })
                });
            if is_frame_parameter {
                continue;
            }
            if !is_parameter_root
                && !matches!(
                    &instruction.kind,
                    CfgInstructionKind::MakeStruct { .. }
                        | CfgInstructionKind::StructField { .. }
                        | CfgInstructionKind::StructReplace { .. }
                        | CfgInstructionKind::Call { .. }
                )
            {
                continue;
            }
            if !inline_scalar_records.contains(&result.id) {
                continue;
            }
            let layout = frame_layouts.record(result.ty).ok_or_else(|| {
                fail(
                    Some(instruction.source),
                    "inline scalar record has no checked frame layout",
                )
            })?;
            let byte_size = layout
                .word_kinds
                .len()
                .checked_mul(std::mem::size_of::<u64>())
                .and_then(|size| u32::try_from(size).ok())
                .filter(|size| *size != 0)
                .ok_or_else(|| {
                    fail(
                        Some(instruction.source),
                        "inline scalar record exceeds the Cranelift stack-slot range",
                    )
                })?;
            let slot = builder.create_sized_stack_slot(StackSlotData::new(
                StackSlotKind::ExplicitSlot,
                byte_size,
                3,
            ));
            inline_scalar_record_slots.insert(result.id, slot);
        }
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
    let shared_cell_slots = native_shared_cell_slots(function)?;
    let mut shared_cell_handles = HashMap::with_capacity(shared_cell_slots.len());
    let mut shared_cell_initialized = HashMap::with_capacity(shared_cell_slots.len());
    for slot in &shared_cell_slots {
        shared_cell_handles.insert(*slot, builder.declare_var(types::I64));
        shared_cell_initialized.insert(*slot, builder.declare_var(types::I32));
    }
    let mut array_iteration_variables = HashMap::new();
    for cfg_block in &function.blocks {
        if matches!(cfg_block.terminator, CfgTerminator::ForEachArray { .. }) {
            let variable = builder.declare_var(types::I64);
            array_iteration_variables.insert(cfg_block.id, variable);
        }
    }

    let direct_function_values = function_target_values
        .iter()
        .filter_map(|(value, targets)| (targets.len() == 1).then(|| (*value, targets[0])))
        .collect::<HashMap<_, _>>();
    let enum_constructor_values = native_enum_constructor_values(program, function);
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
    let hidden_parameters = 1 + usize::from(native_frame_return);
    if entry_parameters.len()
        != function.parameters.len() + function.captures.len() + hidden_parameters
    {
        return Err(fail(
            None,
            "native function hidden context layout is inconsistent",
        ));
    }
    let native_context = entry_parameters[0];
    let native_frame_return_buffer = native_frame_return.then(|| entry_parameters[1]);
    builder.switch_to_block(prologue);
    let zero_iteration = builder.ins().iconst(types::I64, 0);
    for variable in array_iteration_variables.values().copied() {
        builder.def_var(variable, zero_iteration);
    }
    let zero_cell = builder.ins().iconst(types::I64, 0);
    let zero_flag = builder.ins().iconst(types::I32, 0);
    for slot in &shared_cell_slots {
        builder.def_var(shared_cell_handles[slot], zero_cell);
        builder.def_var(shared_cell_initialized[slot], zero_flag);
    }
    let mut parameter_frame_slots = HashMap::new();
    let mut parameter_owner_variables = HashMap::new();
    for (parameter_index, (parameter, value)) in function
        .parameters
        .iter()
        .zip(entry_parameters.iter().copied().skip(hidden_parameters))
        .enumerate()
    {
        let slot = function
            .slot_for_binding(parameter.binding)
            .ok_or_else(|| fail(None, "function parameter has no local slot"))?;
        let variable = local_variables
            .get(slot.0)
            .copied()
            .ok_or_else(|| fail(None, "function parameter local slot is invalid"))?;
        if function.asynchronous && inline_record_selection.parameter_roots.contains_key(&slot) {
            let owner_variable = builder.declare_var(types::I64);
            builder.def_var(owner_variable, value);
            parameter_owner_variables.insert(slot, owner_variable);
        }
        if native_frame_parameter_indices.contains(&parameter_index) {
            let frame_address = if pointer_type == types::I64 {
                value
            } else {
                builder.ins().uextend(types::I64, value)
            };
            builder.def_var(variable, frame_address);
            continue;
        }
        // Keep the incoming owner handle available on the checked error edge
        // while a local typed frame is being materialized.
        builder.def_var(variable, value);
        if let Some(root) = inline_record_selection.parameter_roots.get(&slot) {
            let stack_slot = inline_scalar_record_slots
                .get(root)
                .copied()
                .ok_or_else(|| {
                    fail(
                        None,
                        "inline scalar record parameter has no checked stack frame",
                    )
                })?;
            parameter_frame_slots.insert(slot, (stack_slot, parameter.ty));
        }
    }
    for (capture, value) in function.captures.iter().zip(
        entry_parameters
            .iter()
            .copied()
            .skip(hidden_parameters + function.parameters.len()),
    ) {
        let slot = function
            .slot_for_binding(capture.binding)
            .ok_or_else(|| fail(None, "closure capture has no local slot"))?;
        let variable = local_variables
            .get(slot.0)
            .copied()
            .ok_or_else(|| fail(None, "closure capture local slot is invalid"))?;
        if capture.mode == crate::typed_hir::CaptureMode::SharedCell {
            let zero_local = builder.ins().iconst(types::I64, 0);
            builder.def_var(variable, zero_local);
            builder.def_var(shared_cell_handles[&slot.0], value);
            let initialized = builder.ins().iconst(types::I32, 1);
            builder.def_var(shared_cell_initialized[&slot.0], initialized);
        } else {
            builder.def_var(variable, value);
        }
    }
    let owner_parameter_by_value = inline_record_selection
        .origins
        .iter()
        .filter_map(|(value, origin)| {
            inline_record_selection
                .parameter_roots
                .iter()
                .find_map(|(slot, root)| (root == origin).then_some((*value, *slot)))
        })
        .collect::<HashMap<_, _>>();
    let root_count = |point: &CfgSafepointLiveness| {
        let inline_record_roots = point
            .live_slots
            .iter()
            .filter(|local| inline_record_selection.locals.contains_key(&local.slot))
            .filter_map(|local| frame_layouts.record(local.ty))
            .map(|layout| {
                layout.reference_word_offsets.len()
                    + layout
                        .fields
                        .iter()
                        .filter(|field| {
                            field.shape
                                == crate::native_frame_layout::NativeFrameValueShape::Tagged
                        })
                        .count()
            })
            .chain(
                point
                    .live_values
                    .iter()
                    .filter(|value| inline_scalar_records.contains(&value.id))
                    .filter_map(|value| frame_layouts.record(value.ty))
                    .map(|layout| {
                        layout.reference_word_offsets.len()
                            + layout
                                .fields
                                .iter()
                                .filter(|field| {
                                    field.shape
                                        == crate::native_frame_layout::NativeFrameValueShape::Tagged
                                })
                                .count()
                    }),
            )
            .sum::<usize>();
        point
            .live_slots
            .len()
            .saturating_add(
                point
                    .live_slots
                    .iter()
                    .filter(|local| shared_cell_slots.contains(&local.slot.0))
                    .count(),
            )
            .saturating_add(point.live_values.len())
            .saturating_add(inline_record_roots)
    };
    let mut root_capacity = safepoints
        .iter()
        .chain(terminator_safepoints)
        .map(|point| root_count(point))
        .max()
        .unwrap_or(0);
    for point in safepoints {
        let Some(instruction) = function
            .blocks
            .get(point.block.0)
            .and_then(|block| block.instructions.get(point.instruction_index))
        else {
            return Err(fail(
                None,
                "native safepoint has no matching CFG instruction",
            ));
        };
        let CfgInstructionKind::Call { callee, .. } = &instruction.kind else {
            continue;
        };
        let captured_arguments = function_target_values
            .get(&callee.id)
            .into_iter()
            .flatten()
            .filter_map(|target| find_declaration(program, *target))
            .map(|target| target.captures.len())
            .max()
            .unwrap_or(0);
        root_capacity = root_capacity.max(root_count(point).saturating_add(captured_arguments));
    }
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
    for slot in rematerialized_parameters {
        let (stack_slot, parameter_type) = parameter_frame_slots.get(slot).copied().ok_or_else(|| {
            fail(None, "rematerialized async parameter has no checked stack frame")
        })?;
        let owner_variable = parameter_owner_variables.get(slot).copied().ok_or_else(|| {
            fail(None, "rematerialized async parameter has no owner argument")
        })?;
        let owner = builder.use_var(owner_variable);
        let source = function
            .blocks
            .iter()
            .flat_map(|block| &block.instructions)
            .find(|instruction| {
                matches!(&instruction.kind, CfgInstructionKind::LoadLocal(load_slot) if *load_slot == *slot)
            })
            .map(|instruction| instruction.source)
            .ok_or_else(|| fail(None, "rematerialized async parameter has no checked load"))?;
        lower_native_owner_record_into_frame(
            program,
            function,
            source,
            parameter_type,
            owner,
            0,
            stack_slot,
            frame_layouts,
            pointer_type,
            module,
            struct_fields_id,
            native_context,
            error_block,
            &mut builder,
        )?;
        let address = builder.ins().stack_addr(pointer_type, stack_slot, 0);
        let frame_address = if pointer_type == types::I64 {
            address
        } else {
            builder.ins().uextend(types::I64, address)
        };
        let variable = local_variables
            .get(slot.0)
            .copied()
            .ok_or_else(|| fail(None, "rematerialized async local slot is invalid"))?;
        builder.def_var(variable, frame_address);
    }
    let mut phi_edges = Vec::<(Block, CfgBlockId, CfgBlockId)>::new();
    if suspensions.is_empty() && call_continuations.is_empty() {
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
            let cancel_state = native_cancellation_resume_state(
                function.module,
                function.blocks.len(),
                suspension.block,
            )
            .map_err(|error| fail(None, &error.message))?;
            let matches_resume_state =
                builder
                    .ins()
                    .icmp_imm_s(IntCC::Equal, resume_state, i64::from(state));
            let matches_cancel_state =
                builder
                    .ins()
                    .icmp_imm_s(IntCC::Equal, resume_state, i64::from(cancel_state));
            let matches_state = builder
                .ins()
                .bor(matches_resume_state, matches_cancel_state);
            let next_dispatch = builder.create_block();
            let resume_block = blocks
                .get(&suspension.resume)
                .copied()
                .ok_or_else(|| fail(None, "native resume target does not exist"))?;
            let cancel_block = blocks
                .get(&suspension.cancel)
                .copied()
                .ok_or_else(|| fail(None, "native cancellation target does not exist"))?;
            let restore_block = builder.create_block();
            builder
                .ins()
                .brif(matches_state, restore_block, &[], next_dispatch, &[]);
            builder.switch_to_block(restore_block);
            for slot in &suspension.live_slots {
                if rematerialized_parameters.contains(slot) {
                    continue;
                }
                let variable = local_variables
                    .get(slot.0)
                    .copied()
                    .ok_or_else(|| fail(None, "live local slot is outside the function"))?;
                if let Some(record_spill) = continuation_layout.inline_locals.get(slot) {
                    let root = inline_record_selection
                        .locals
                        .get(slot)
                        .copied()
                        .ok_or_else(|| fail(None, "inline record local has no SSA owner"))?;
                    let stack_slot = inline_scalar_record_slots
                        .get(&root)
                        .copied()
                        .ok_or_else(|| fail(None, "inline record local has no stack slot"))?;
                    let local_type = function
                        .locals
                        .iter()
                        .find(|local| local.slot == *slot)
                        .map(|local| local.ty)
                        .ok_or_else(|| fail(None, "inline record local has no checked type"))?;
                    let record = frame_layouts
                        .record(local_type)
                        .ok_or_else(|| fail(None, "inline record local has no checked layout"))?;
                    let address = restore_native_inline_record(
                        program,
                        &frame_layouts,
                        function,
                        record,
                        record_spill,
                        stack_slot,
                        native_context,
                        pointer_type,
                        error_block,
                        &mut builder,
                    )?;
                    builder.def_var(variable, address);
                    continue;
                }
                let spill = continuation_layout
                    .locals
                    .get(slot)
                    .ok_or_else(|| fail(None, "live local has no native continuation slot"))?;
                let payload = native_frame_spill_load(
                    native_context,
                    pointer_type,
                    spill.index,
                    function,
                    &mut builder,
                )?;
                builder.def_var(variable, payload);
                if let Some(cell_spill) = continuation_layout.shared_cells.get(slot) {
                    let cell = native_frame_spill_load(
                        native_context,
                        pointer_type,
                        cell_spill.index,
                        function,
                        &mut builder,
                    )?;
                    let is_initialized = native_frame_spill_is_initialized(
                        native_context,
                        pointer_type,
                        cell_spill.index,
                        function,
                        &mut builder,
                    )?;
                    let initialized = builder.ins().uextend(types::I32, is_initialized);
                    builder.def_var(shared_cell_handles[&slot.0], cell);
                    builder.def_var(shared_cell_initialized[&slot.0], initialized);
                }
            }
            for value in &suspension.live_values {
                if enum_constructor_values.contains_key(&value.id) {
                    continue;
                }
                let variable = value_variables
                    .get(value.id.0)
                    .copied()
                    .ok_or_else(|| fail(None, "live CFG value identity is outside the function"))?;
                if let Some(record_spill) = continuation_layout.inline_records.get(&value.id) {
                    let record = frame_layouts.record(value.ty).ok_or_else(|| {
                        fail(None, "resumed inline record has no checked frame layout")
                    })?;
                    let root = inline_record_selection
                        .origins
                        .get(&value.id)
                        .copied()
                        .ok_or_else(|| fail(None, "inline record value has no stack owner"))?;
                    let slot = inline_scalar_record_slots
                        .get(&root)
                        .copied()
                        .ok_or_else(|| {
                            fail(None, "resumed inline record has no invocation stack slot")
                        })?;
                    let address = restore_native_inline_record(
                        program,
                        &frame_layouts,
                        function,
                        record,
                        record_spill,
                        slot,
                        native_context,
                        pointer_type,
                        error_block,
                        &mut builder,
                    )?;
                    builder.def_var(variable, address);
                    continue;
                }
                let spill = continuation_layout
                    .values
                    .get(&value.id)
                    .ok_or_else(|| fail(None, "live CFG value has no native continuation slot"))?;
                let payload = native_frame_spill_load(
                    native_context,
                    pointer_type,
                    spill.index,
                    function,
                    &mut builder,
                )?;
                builder.def_var(variable, payload);
            }
            let route_cancel =
                builder
                    .ins()
                    .icmp_imm_s(IntCC::Equal, resume_state, i64::from(cancel_state));
            builder
                .ins()
                .brif(route_cancel, cancel_block, &[], resume_block, &[]);
            dispatch_block = next_dispatch;
        }
        for (call_index, continuation) in call_continuations.iter().enumerate() {
            builder.switch_to_block(dispatch_block);
            let state =
                native_call_resume_state(function.module, function.blocks.len(), call_index)
                    .map_err(|error| fail(None, &error.message))?;
            let matches_state =
                builder
                    .ins()
                    .icmp_imm_s(IntCC::Equal, resume_state, i64::from(state));
            let next_dispatch = builder.create_block();
            let restore_block = builder.create_block();
            builder
                .ins()
                .brif(matches_state, restore_block, &[], next_dispatch, &[]);
            builder.switch_to_block(restore_block);
            for local in &continuation.live_slots {
                let slot = local.slot;
                if rematerialized_parameters.contains(&slot) {
                    continue;
                }
                let variable = local_variables
                    .get(slot.0)
                    .copied()
                    .ok_or_else(|| fail(None, "async-call live local is outside the function"))?;
                if let Some(record_spill) = continuation_layout.inline_locals.get(&slot) {
                    let root = inline_record_selection
                        .locals
                        .get(&slot)
                        .copied()
                        .ok_or_else(|| fail(None, "async-call inline local has no SSA owner"))?;
                    let stack_slot = inline_scalar_record_slots
                        .get(&root)
                        .copied()
                        .ok_or_else(|| fail(None, "async-call inline local has no stack slot"))?;
                    let record = frame_layouts.record(local.ty).ok_or_else(|| {
                        fail(None, "async-call inline local has no checked layout")
                    })?;
                    let address = restore_native_inline_record(
                        program,
                        &frame_layouts,
                        function,
                        record,
                        record_spill,
                        stack_slot,
                        native_context,
                        pointer_type,
                        error_block,
                        &mut builder,
                    )?;
                    builder.def_var(variable, address);
                    continue;
                }
                let spill = continuation_layout
                    .locals
                    .get(&slot)
                    .ok_or_else(|| fail(None, "async-call live local has no spill slot"))?;
                let payload = native_frame_spill_load(
                    native_context,
                    pointer_type,
                    spill.index,
                    function,
                    &mut builder,
                )?;
                builder.def_var(variable, payload);
                if let Some(cell_spill) = continuation_layout.shared_cells.get(&slot) {
                    let cell = native_frame_spill_load(
                        native_context,
                        pointer_type,
                        cell_spill.index,
                        function,
                        &mut builder,
                    )?;
                    let is_initialized = native_frame_spill_is_initialized(
                        native_context,
                        pointer_type,
                        cell_spill.index,
                        function,
                        &mut builder,
                    )?;
                    let initialized = builder.ins().uextend(types::I32, is_initialized);
                    builder.def_var(shared_cell_handles[&slot.0], cell);
                    builder.def_var(shared_cell_initialized[&slot.0], initialized);
                }
            }
            for value in &continuation.live_values {
                if enum_constructor_values.contains_key(&value.id) {
                    continue;
                }
                let variable = value_variables
                    .get(value.id.0)
                    .copied()
                    .ok_or_else(|| fail(None, "async-call live value is outside the function"))?;
                if let Some(record_spill) = continuation_layout.inline_records.get(&value.id) {
                    let record = frame_layouts.record(value.ty).ok_or_else(|| {
                        fail(None, "async-call inline value has no checked layout")
                    })?;
                    let root = inline_record_selection
                        .origins
                        .get(&value.id)
                        .copied()
                        .ok_or_else(|| fail(None, "async-call inline value has no stack owner"))?;
                    let stack_slot = inline_scalar_record_slots
                        .get(&root)
                        .copied()
                        .ok_or_else(|| fail(None, "async-call inline value has no stack slot"))?;
                    let address = restore_native_inline_record(
                        program,
                        &frame_layouts,
                        function,
                        record,
                        record_spill,
                        stack_slot,
                        native_context,
                        pointer_type,
                        error_block,
                        &mut builder,
                    )?;
                    builder.def_var(variable, address);
                    continue;
                }
                let spill = continuation_layout
                    .values
                    .get(&value.id)
                    .ok_or_else(|| fail(None, "async-call live value has no spill slot"))?;
                let payload = native_frame_spill_load(
                    native_context,
                    pointer_type,
                    spill.index,
                    function,
                    &mut builder,
                )?;
                builder.def_var(variable, payload);
            }
            let call_instruction = function
                .blocks
                .iter()
                .find(|block| block.id == continuation.block)
                .and_then(|block| block.instructions.get(continuation.instruction_index))
                .ok_or_else(|| fail(None, "async-call continuation has no source instruction"))?;
            let call_result_type = match (&call_instruction.kind, call_instruction.result) {
                (CfgInstructionKind::Call { callee, .. }, Some(result)) => {
                    let is_native_sync_activation = function_target_values
                        .get(&callee.id)
                        .is_some_and(|targets| {
                            !targets.is_empty()
                                && targets.iter().all(|target| {
                                    find_declaration(program, *target).is_some_and(|target| {
                                        !target.asynchronous
                                            && native_function_identity(target).is_some_and(
                                                |identity| {
                                                    native_activation_declarations
                                                        .contains(&identity)
                                                },
                                            )
                                    })
                                })
                        });
                    is_native_sync_activation.then_some(result)
                }
                _ => None,
            };
            if let Some(result) = call_result_type {
                let expected_tag = native_value_tag(program, result.ty).ok_or_else(|| {
                    fail(None, "synchronous activation result has no native ABI tag")
                })?;
                if !matches!(
                    expected_tag,
                    VJ_VALUE_INT
                        | VJ_VALUE_BOOL
                        | VJ_VALUE_FLOAT64
                        | VJ_VALUE_NULL
                        | VJ_VALUE_HEAP_HANDLE
                        | VJ_VALUE_TASK_HANDLE
                ) {
                    return Err(fail(
                        None,
                        "synchronous activation result has no supported ABI representation",
                    ));
                }
                let helper = module.declare_func_in_func(resume_value_id, builder.func);
                let expected_tag = builder.ins().iconst(types::I32, i64::from(expected_tag));
                let expected_type = builder
                    .ins()
                    .iconst(types::I32, i64::from(result.ty.index()));
                let resumed = builder
                    .ins()
                    .call(helper, &[native_context, expected_tag, expected_type]);
                guard_native_status(&mut builder, native_context, error_block);
                let payload = builder
                    .inst_results(resumed)
                    .first()
                    .copied()
                    .ok_or_else(|| {
                        fail(
                            None,
                            "synchronous activation resume helper returned no value",
                        )
                    })?;
                let variable = value_variables.get(result.id.0).copied().ok_or_else(|| {
                    fail(None, "synchronous activation result is not a CFG value")
                })?;
                builder.def_var(variable, payload);
            }
            let resume = call_resume_blocks
                .get(&(continuation.block, continuation.instruction_index))
                .copied()
                .ok_or_else(|| fail(None, "async-call continuation block is missing"))?;
            builder.ins().jump(resume, &[]);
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
        if cfg_block.id == function.entry {
            for (slot, (stack_slot, parameter_type)) in &parameter_frame_slots {
                if rematerialized_parameters.contains(slot) {
                    continue;
                }
                let variable = local_variables
                    .get(slot.0)
                    .copied()
                    .ok_or_else(|| fail(None, "inline parameter frame slot is invalid"))?;
                let incoming_handle = builder.use_var(variable);
                let layout = frame_layouts.record(*parameter_type).ok_or_else(|| {
                    fail(
                        None,
                        "inline scalar record parameter has no checked frame layout",
                    )
                })?;
                let Some(TypeKind::Nominal { declaration, .. }) =
                    program.types().get(*parameter_type).ok()
                else {
                    return Err(fail(None, "inline scalar record parameter is not nominal"));
                };
                let module_index = u32::try_from(declaration.module.index())
                    .map_err(|_| fail(None, "native struct module index exceeds ABI range"))?;
                let item_index = u32::try_from(declaration.item_index)
                    .map_err(|_| fail(None, "native struct declaration index exceeds ABI range"))?;
                let type_index = u32::try_from(parameter_type.index())
                    .map_err(|_| fail(None, "native struct type index exceeds ABI range"))?;
                let helper = module.declare_func_in_func(struct_field_id, builder.func);
                for field in layout.fields.iter() {
                    let field_type_index = u32::try_from(field.type_id.index())
                        .map_err(|_| fail(None, "native struct field type exceeds ABI range"))?;
                    let field_index = u32::try_from(field.index)
                        .map_err(|_| fail(None, "native struct field index exceeds ABI range"))?;
                    let module_index_value =
                        builder.ins().iconst(types::I32, i64::from(module_index));
                    let item_index_value = builder.ins().iconst(types::I32, i64::from(item_index));
                    let type_index_value = builder.ins().iconst(types::I32, i64::from(type_index));
                    let field_type_index_value = builder
                        .ins()
                        .iconst(types::I32, i64::from(field_type_index));
                    let field_index_value =
                        builder.ins().iconst(types::I32, i64::from(field_index));
                    let call = builder.ins().call(
                        helper,
                        &[
                            native_context,
                            incoming_handle,
                            module_index_value,
                            item_index_value,
                            type_index_value,
                            field_type_index_value,
                            field_index_value,
                        ],
                    );
                    let payload = *builder.inst_results(call).first().ok_or_else(|| {
                        fail(None, "native struct field helper returned no value")
                    })?;
                    let offset = native_inline_record_byte_offset(field, function)?;
                    let address = builder.ins().stack_addr(pointer_type, *stack_slot, offset);
                    builder
                        .ins()
                        .store(MemFlagsData::trusted(), payload, address, 0);
                    guard_native_status(&mut builder, native_context, error_block);
                }
                let frame_address = builder.ins().stack_addr(pointer_type, *stack_slot, 0);
                let frame_value = if pointer_type == types::I64 {
                    frame_address
                } else {
                    builder.ins().uextend(types::I64, frame_address)
                };
                builder.def_var(variable, frame_value);
            }
        }
        for (instruction_index, instruction) in cfg_block.instructions.iter().enumerate() {
            let async_call_continuation = native_function_identity(function)
                .is_some_and(|declaration| native_activation_declarations.contains(&declaration))
                && match &instruction.kind {
                    CfgInstructionKind::Call { callee, .. } => function_target_values
                        .get(&callee.id)
                        .is_some_and(|targets| {
                            targets
                                .iter()
                                .any(|target| native_activation_declarations.contains(target))
                        }),
                    _ => false,
                };
            if let CfgInstructionKind::ClearArrayIteration(header) = &instruction.kind {
                if instruction.result.is_some() {
                    return Err(fail(
                        Some(instruction.source),
                        "array iteration reset must not produce a CFG value",
                    ));
                }
                let variable = array_iteration_variables
                    .get(header)
                    .copied()
                    .ok_or_else(|| {
                        fail(
                            Some(instruction.source),
                            "array iteration reset does not identify a native loop",
                        )
                    })?;
                let zero = builder.ins().iconst(types::I64, 0);
                builder.def_var(variable, zero);
                continue;
            }
            if matches!(&instruction.kind, CfgInstructionKind::Phi(_)) {
                continue;
            }
            if let CfgInstructionKind::StoreGlobal { declaration, value } = &instruction.kind {
                if instruction.result.is_some() {
                    return Err(fail(
                        Some(instruction.source),
                        "global stores must not produce a CFG value",
                    ));
                }
                let global = program
                    .modules
                    .iter()
                    .flat_map(|module| &module.globals)
                    .find(|global| global.declaration == *declaration)
                    .ok_or_else(|| {
                        fail(
                            Some(instruction.source),
                            "global store has no checked declaration",
                        )
                    })?;
                if !global.mutable || global.ty != value.ty {
                    return Err(fail(
                        Some(instruction.source),
                        "global store does not match a mutable checked global",
                    ));
                }
                if !native_global_storage_type_supported(program, value.ty) {
                    return Err(fail(
                        Some(instruction.source),
                        "native mutable global has no supported checked ABI representation",
                    ));
                }
                let module_index = u32::try_from(declaration.module.index()).map_err(|_| {
                    fail(
                        Some(instruction.source),
                        "global module index exceeds ABI range",
                    )
                })?;
                let item_index = u32::try_from(declaration.item_index).map_err(|_| {
                    fail(
                        Some(instruction.source),
                        "global item index exceeds ABI range",
                    )
                })?;
                let value_tag = native_value_tag(program, value.ty).ok_or_else(|| {
                    fail(
                        Some(instruction.source),
                        "global value has no native ABI tag",
                    )
                })?;
                let value = use_value(&mut builder, &value_variables, value.id, function)
                    .map_err(|message| fail(Some(instruction.source), &message))?;
                let module_index = builder.ins().iconst(types::I32, i64::from(module_index));
                let item_index = builder.ins().iconst(types::I32, i64::from(item_index));
                let type_index = builder
                    .ins()
                    .iconst(types::I32, i64::from(global.ty.index()));
                let value_tag = builder.ins().iconst(types::I32, i64::from(value_tag));
                let helper = module.declare_func_in_func(global_store_id, builder.func);
                let call = builder.ins().call(
                    helper,
                    &[
                        native_context,
                        module_index,
                        item_index,
                        type_index,
                        value_tag,
                        value,
                    ],
                );
                guard_native_status(&mut builder, native_context, error_block);
                if builder.inst_results(call).is_empty() {
                    return Err(fail(
                        Some(instruction.source),
                        "native global store helper returned no status",
                    ));
                }
                continue;
            }
            if let CfgInstructionKind::StoreLocal { slot, value } = &instruction.kind {
                if instruction.result.is_some() {
                    return Err(fail(
                        Some(instruction.source),
                        "local stores must not produce a CFG value",
                    ));
                }
                if !is_builtin(program, Some(value.ty), BuiltinType::Int)
                    && !is_builtin(program, Some(value.ty), BuiltinType::Bool)
                    && !is_builtin(program, Some(value.ty), BuiltinType::Float)
                    && !is_builtin(program, Some(value.ty), BuiltinType::String)
                    && !is_builtin(program, Some(value.ty), BuiltinType::Bytes)
                    && !is_native_int_array(program, value.ty)
                    && !is_native_string_array(program, value.ty)
                    && !is_native_function_array(program, value.ty)
                    && !is_native_struct_array(program, value.ty)
                    && !is_native_generic_array(program, value.ty)
                    && !is_native_supported_struct(program, value.ty)
                    && !is_native_payload_enum(program, value.ty)
                    && !is_native_unit_enum(program, value.ty)
                    && !is_native_optional_heap_value(program, value.ty)
                    && !(is_task_type(program, value.ty) && !shared_cell_slots.contains(&slot.0))
                    && !is_native_callable_result(program, value.ty)
                    && !function_target_values.contains_key(&value.id)
                {
                    return Err(fail(
                        Some(instruction.source),
                        "native baseline local stores require supported scalar/heap values or statically resolved functions",
                    ));
                }
                let Some(variable) = local_variables.get(slot.0).copied() else {
                    return Err(fail(Some(instruction.source), "invalid local slot"));
                };
                let value_ty = value.ty;
                let shared_cell_store_tag = if shared_cell_slots.contains(&slot.0) {
                    Some(
                        native_value_tag_with_targets(
                            program,
                            function,
                            value,
                            function_target_values,
                        )
                        .ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native shared-cell stores require a supported checked value type",
                            )
                        })?,
                    )
                } else {
                    None
                };
                let value = use_value(&mut builder, &value_variables, value.id, function)
                    .map_err(|message| fail(Some(instruction.source), &message))?;
                if shared_cell_slots.contains(&slot.0) {
                    let initialized = builder.use_var(shared_cell_initialized[&slot.0]);
                    let has_cell = builder.ins().icmp_imm_s(IntCC::NotEqual, initialized, 0);
                    let cell_block = builder.create_block();
                    let local_block = builder.create_block();
                    let merge_block = builder.create_block();
                    builder
                        .ins()
                        .brif(has_cell, cell_block, &[], local_block, &[]);
                    builder.switch_to_block(cell_block);
                    let tag = shared_cell_store_tag.ok_or_else(|| {
                        fail(
                            Some(instruction.source),
                            "native shared-cell store has no supported ABI value tag",
                        )
                    })?;
                    let tag = builder.ins().iconst(types::I32, i64::from(tag));
                    let type_index = builder
                        .ins()
                        .iconst(types::I32, i64::from(value_ty.index()));
                    let cell = builder.use_var(shared_cell_handles[&slot.0]);
                    let helper = module.declare_func_in_func(cell_store_id, builder.func);
                    let call = builder
                        .ins()
                        .call(helper, &[native_context, cell, type_index, tag, value]);
                    guard_native_status(&mut builder, native_context, error_block);
                    if builder.inst_results(call).is_empty() {
                        return Err(fail(
                            Some(instruction.source),
                            "native shared-cell store helper returned no status",
                        ));
                    }
                    builder.ins().jump(merge_block, &[]);
                    builder.switch_to_block(local_block);
                    builder.def_var(variable, value);
                    builder.ins().jump(merge_block, &[]);
                    builder.switch_to_block(merge_block);
                } else {
                    builder.def_var(variable, value);
                }
                continue;
            }
            let Some(result) = instruction.result else {
                return Err(fail(
                    Some(instruction.source),
                    "native baseline prototype only accepts value-producing instructions",
                ));
            };
            let mut safepoint_root_count = 0;
            let mut roots_published = false;
            if instruction_may_safepoint(&instruction.kind)
                && let Some(root_layout) = &native_roots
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
                safepoint_root_count = store_native_safepoint_roots(
                    program,
                    function,
                    frame_layouts,
                    pointer_type,
                    instruction.source,
                    point,
                    function_target_values,
                    &host_function_values,
                    &value_variables,
                    &enum_constructor_values,
                    inline_scalar_records,
                    &inline_record_selection.locals,
                    &local_variables,
                    &shared_cell_slots,
                    &shared_cell_handles,
                    &shared_cell_initialized,
                    root_layout,
                    &mut builder,
                )?;
                // The root node is linked for the whole native function. A call
                // may append temporary closure captures even when its ordinary
                // CFG liveness set is empty, so clear every call safepoint's
                // root count after the instruction.
                roots_published = native_roots.is_some();
            }
            let result_is_int = is_builtin(program, Some(result.ty), BuiltinType::Int);
            let result_is_bool = is_builtin(program, Some(result.ty), BuiltinType::Bool);
            let result_is_float = is_builtin(program, Some(result.ty), BuiltinType::Float);
            let result_is_string = is_builtin(program, Some(result.ty), BuiltinType::String);
            let result_is_task = is_task_type(program, result.ty);
            let result_is_native_int_array = is_native_int_array(program, result.ty);
            let result_is_native_string_array = is_native_string_array(program, result.ty);
            let result_is_native_struct_array = is_native_struct_array(program, result.ty);
            let result_is_native_supported_struct = is_native_supported_struct(program, result.ty);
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
            if native_value_tag(program, result.ty).is_none()
                && !(matches!(&instruction.kind, CfgInstructionKind::Call { .. })
                    && is_builtin(program, Some(result.ty), BuiltinType::Void))
                && !(matches!(&instruction.kind, CfgInstructionKind::ArrayAppend { .. })
                    && is_builtin(program, Some(result.ty), BuiltinType::Void))
                && !(matches!(&instruction.kind, CfgInstructionKind::ResumeValue)
                    && is_builtin(program, Some(result.ty), BuiltinType::Void))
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
                        if !result_is_string && !is_native_optional_string(program, result.ty) {
                            return Err(fail(
                                Some(instruction.source),
                                "string literal has an unsupported checked type",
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
                CfgInstructionKind::Literal(CfgLiteral::Float(text)) => {
                    if !result_is_float {
                        return Err(fail(
                            Some(instruction.source),
                            "float literal has a non-Float checked type",
                        ));
                    }
                    let value = text.replace('_', "").parse::<f64>().map_err(|_| {
                        fail(Some(instruction.source), "invalid checked float literal")
                    })?;
                    builder.ins().iconst(types::I64, value.to_bits() as i64)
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
                CfgInstructionKind::Literal(CfgLiteral::Null) => {
                    if !is_native_optional_heap_value(program, result.ty) {
                        return Err(fail(
                            Some(instruction.source),
                            "native null literals require a supported optional heap value",
                        ));
                    }
                    builder.ins().iconst(types::I64, 0)
                }
                CfgInstructionKind::MakeClosure { code, captures } => {
                    let declaration = synthetic_closure_declaration(*code).ok_or_else(|| {
                        fail(
                            Some(instruction.source),
                            "native closure identity exceeds function-ID range",
                        )
                    })?;
                    if !function_target_values
                        .get(&result.id)
                        .is_some_and(|targets| targets.as_slice() == [declaration])
                    {
                        return Err(fail(
                            Some(instruction.source),
                            "native closure does not resolve to one statically known target",
                        ));
                    }
                    if !native_closure_type_matches(program, result.ty, declaration, captures) {
                        return Err(fail(
                            Some(instruction.source),
                            "native closure capture layout or function signature does not match its checked target",
                        ));
                    }
                    let module_index = u32::try_from(declaration.module.index()).map_err(|_| {
                        fail(
                            Some(instruction.source),
                            "native closure module index exceeds ABI range",
                        )
                    })?;
                    if captures.is_empty() {
                        // A captureless lambda still has closure identity and
                        // lifetime. Materialize it in the execution owner's
                        // native value arena instead of erasing it to a named
                        // function ID; host callback retention and async task
                        // roots must keep the same callable alive.
                        let helper = module.declare_func_in_func(closure_create_id, builder.func);
                        let span_start = u32::try_from(code.span.start).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "native closure span start exceeds ABI range",
                            )
                        })?;
                        let span_end = u32::try_from(code.span.end).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "native closure span end exceeds ABI range",
                            )
                        })?;
                        let module_value =
                            builder.ins().iconst(types::I32, i64::from(module_index));
                        let start_value = builder.ins().iconst(types::I32, i64::from(span_start));
                        let end_value = builder.ins().iconst(types::I32, i64::from(span_end));
                        let no_captures = builder.ins().iconst(types::I64, 0);
                        let no_capture_pointer = builder.ins().iconst(pointer_type, 0);
                        let function_type = builder
                            .ins()
                            .iconst(types::I32, i64::from(result.ty.index()));
                        let call = builder.ins().call(
                            helper,
                            &[
                                native_context,
                                module_value,
                                start_value,
                                end_value,
                                no_capture_pointer,
                                no_captures,
                                function_type,
                            ],
                        );
                        guard_native_status(&mut builder, native_context, error_block);
                        *builder.inst_results(call).first().ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native closure-creation helper returned no handle",
                            )
                        })?
                    } else {
                        if captures.len() > crate::native_values::MAX_NATIVE_STRUCT_FIELDS {
                            return Err(fail(
                                Some(instruction.source),
                                "native closure creation requires a bounded capture environment",
                            ));
                        }
                        let byte_size = captures
                            .len()
                            .checked_mul(std::mem::size_of::<NativeStructField>())
                            .and_then(|size| u32::try_from(size).ok())
                            .ok_or_else(|| {
                                fail(
                                    Some(instruction.source),
                                    "native closure capture buffer exceeds ABI range",
                                )
                            })?;
                        let capture_slot = builder.create_sized_stack_slot(StackSlotData::new(
                            StackSlotKind::ExplicitSlot,
                            byte_size,
                            3,
                        ));
                        for (index, capture) in captures.iter().enumerate() {
                            let tag = match capture.mode {
                                crate::typed_hir::CaptureMode::SharedCell => VJ_VALUE_HEAP_HANDLE,
                                crate::typed_hir::CaptureMode::Value => {
                                    native_closure_capture_value_tag(program, capture.ty)
                                        .ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "native closure capture needs a uniquely known supported ABI value",
                                    )
                                        })?
                                }
                            };
                            let variable = local_variables
                                .get(capture.slot.0)
                                .copied()
                                .ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "native closure capture local slot is invalid",
                                    )
                                })?;
                            let payload = if capture.mode
                                == crate::typed_hir::CaptureMode::SharedCell
                            {
                                if !shared_cell_slots.contains(&capture.slot.0) {
                                    return Err(fail(
                                        Some(instruction.source),
                                        "shared closure capture has no native cell slot",
                                    ));
                                }
                                let initialized =
                                    builder.use_var(shared_cell_initialized[&capture.slot.0]);
                                let has_cell =
                                    builder.ins().icmp_imm_s(IntCC::NotEqual, initialized, 0);
                                let existing_block = builder.create_block();
                                let create_block = builder.create_block();
                                let merge_block = builder.create_block();
                                builder.append_block_param(merge_block, types::I64);
                                builder.ins().brif(
                                    has_cell,
                                    existing_block,
                                    &[],
                                    create_block,
                                    &[],
                                );
                                builder.switch_to_block(existing_block);
                                let existing =
                                    builder.use_var(shared_cell_handles[&capture.slot.0]);
                                builder
                                    .ins()
                                    .jump(merge_block, &[BlockArg::Value(existing)]);
                                builder.switch_to_block(create_block);
                                let value_tag = native_closure_capture_value_tag(
                                    program, capture.ty,
                                )
                                .ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "shared cell initializer has no supported native value tag",
                                    )
                                })?;
                                let value_tag =
                                    builder.ins().iconst(types::I32, i64::from(value_tag));
                                let type_index = builder
                                    .ins()
                                    .iconst(types::I32, i64::from(capture.ty.index()));
                                let value = builder.use_var(variable);
                                let helper =
                                    module.declare_func_in_func(cell_create_id, builder.func);
                                let call = builder
                                    .ins()
                                    .call(helper, &[native_context, type_index, value_tag, value]);
                                guard_native_status(&mut builder, native_context, error_block);
                                let Some(created) = builder.inst_results(call).first().copied()
                                else {
                                    return Err(fail(
                                        Some(instruction.source),
                                        "native shared-cell creation helper returned no value",
                                    ));
                                };
                                builder.def_var(shared_cell_handles[&capture.slot.0], created);
                                let initialized = builder.ins().iconst(types::I32, 1);
                                builder
                                    .def_var(shared_cell_initialized[&capture.slot.0], initialized);
                                builder.ins().jump(merge_block, &[BlockArg::Value(created)]);
                                builder.switch_to_block(merge_block);
                                builder.block_params(merge_block)[0]
                            } else if shared_cell_slots.contains(&capture.slot.0) {
                                let initialized =
                                    builder.use_var(shared_cell_initialized[&capture.slot.0]);
                                let has_cell =
                                    builder.ins().icmp_imm_s(IntCC::NotEqual, initialized, 0);
                                let cell_block = builder.create_block();
                                let local_block = builder.create_block();
                                let merge_block = builder.create_block();
                                builder.append_block_param(merge_block, types::I64);
                                builder
                                    .ins()
                                    .brif(has_cell, cell_block, &[], local_block, &[]);
                                builder.switch_to_block(cell_block);
                                let cell = builder.use_var(shared_cell_handles[&capture.slot.0]);
                                let type_index = builder
                                    .ins()
                                    .iconst(types::I32, i64::from(capture.ty.index()));
                                let helper =
                                    module.declare_func_in_func(cell_load_id, builder.func);
                                let call = builder
                                    .ins()
                                    .call(helper, &[native_context, cell, type_index]);
                                guard_native_status(&mut builder, native_context, error_block);
                                let Some(value) = builder.inst_results(call).first().copied()
                                else {
                                    return Err(fail(
                                        Some(instruction.source),
                                        "native shared-cell load helper returned no value",
                                    ));
                                };
                                builder.ins().jump(merge_block, &[BlockArg::Value(value)]);
                                builder.switch_to_block(local_block);
                                let value = builder.use_var(variable);
                                builder.ins().jump(merge_block, &[BlockArg::Value(value)]);
                                builder.switch_to_block(merge_block);
                                builder.block_params(merge_block)[0]
                            } else {
                                builder.use_var(variable)
                            };
                            let offset = index
                                .checked_mul(std::mem::size_of::<NativeStructField>())
                                .and_then(|offset| i32::try_from(offset).ok())
                                .ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "native closure capture offset exceeds Cranelift range",
                                    )
                                })?;
                            let record =
                                builder.ins().stack_addr(pointer_type, capture_slot, offset);
                            let zero_pointer = builder.ins().iconst(pointer_type, 0);
                            let zero = builder.ins().iconst(types::I32, 0);
                            let tag_value = builder.ins().iconst(types::I32, i64::from(tag));
                            let type_index = builder
                                .ins()
                                .iconst(types::I32, i64::from(capture.ty.index()));
                            builder.ins().store(
                                MemFlagsData::trusted(),
                                zero_pointer,
                                record,
                                i32::try_from(std::mem::offset_of!(NativeStructField, name))
                                    .map_err(|_| {
                                        fail(
                                            Some(instruction.source),
                                            "native closure name offset exceeds ABI range",
                                        )
                                    })?,
                            );
                            builder.ins().store(
                                MemFlagsData::trusted(),
                                zero,
                                record,
                                i32::try_from(std::mem::offset_of!(NativeStructField, name_length))
                                    .map_err(|_| {
                                        fail(
                                            Some(instruction.source),
                                            "native closure name-length offset exceeds ABI range",
                                        )
                                    })?,
                            );
                            builder.ins().store(
                                MemFlagsData::trusted(),
                                tag_value,
                                record,
                                i32::try_from(std::mem::offset_of!(NativeStructField, value_tag))
                                    .map_err(|_| {
                                    fail(
                                        Some(instruction.source),
                                        "native closure tag offset exceeds ABI range",
                                    )
                                })?,
                            );
                            builder.ins().store(
                                MemFlagsData::trusted(),
                                zero,
                                record,
                                i32::try_from(std::mem::offset_of!(
                                    NativeStructField,
                                    value_auxiliary
                                ))
                                .map_err(|_| {
                                    fail(
                                        Some(instruction.source),
                                        "native closure auxiliary offset exceeds ABI range",
                                    )
                                })?,
                            );
                            builder.ins().store(
                                MemFlagsData::trusted(),
                                type_index,
                                record,
                                i32::try_from(std::mem::offset_of!(
                                    NativeStructField,
                                    value_type_index
                                ))
                                .map_err(|_| {
                                    fail(
                                        Some(instruction.source),
                                        "native closure type offset exceeds ABI range",
                                    )
                                })?,
                            );
                            builder.ins().store(
                                MemFlagsData::trusted(),
                                payload,
                                record,
                                i32::try_from(std::mem::offset_of!(
                                    NativeStructField,
                                    value_payload
                                ))
                                .map_err(|_| {
                                    fail(
                                        Some(instruction.source),
                                        "native closure payload offset exceeds ABI range",
                                    )
                                })?,
                            );
                        }
                        let helper = module.declare_func_in_func(closure_create_id, builder.func);
                        let span_start = u32::try_from(code.span.start).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "native closure span start exceeds ABI range",
                            )
                        })?;
                        let span_end = u32::try_from(code.span.end).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "native closure span end exceeds ABI range",
                            )
                        })?;
                        let module_value =
                            builder.ins().iconst(types::I32, i64::from(module_index));
                        let start_value = builder.ins().iconst(types::I32, i64::from(span_start));
                        let end_value = builder.ins().iconst(types::I32, i64::from(span_end));
                        let capture_pointer =
                            builder.ins().stack_addr(pointer_type, capture_slot, 0);
                        let capture_count = builder.ins().iconst(
                            types::I64,
                            i64::try_from(captures.len()).map_err(|_| {
                                fail(
                                    Some(instruction.source),
                                    "native closure capture count exceeds ABI range",
                                )
                            })?,
                        );
                        let function_type = builder
                            .ins()
                            .iconst(types::I32, i64::from(result.ty.index()));
                        let call = builder.ins().call(
                            helper,
                            &[
                                native_context,
                                module_value,
                                start_value,
                                end_value,
                                capture_pointer,
                                capture_count,
                                function_type,
                            ],
                        );
                        guard_native_status(&mut builder, native_context, error_block);
                        *builder.inst_results(call).first().ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native closure-creation helper returned no handle",
                            )
                        })?
                    }
                }
                CfgInstructionKind::MakeStruct {
                    declaration,
                    fields,
                } => {
                    let frame_layout = frame_layouts.record(result.ty).ok_or_else(|| {
                        fail(
                            Some(instruction.source),
                            "native struct constructor has no checked frame layout",
                        )
                    })?;
                    let mut checked_fields = fields.iter().collect::<Vec<_>>();
                    checked_fields.sort_unstable_by_key(|(_, field_index, _)| *field_index);
                    if frame_layout.declaration != *declaration
                        || frame_layout.fields.len() != checked_fields.len()
                        || frame_layout.fields.iter().zip(checked_fields.iter()).any(
                            |(layout, (name, field_index, value))| {
                                layout.name != *name
                                    || layout.index != *field_index
                                    || layout.type_id != value.ty
                            },
                        )
                    {
                        return Err(fail(
                            Some(instruction.source),
                            "native struct constructor does not match its checked frame layout",
                        ));
                    }
                    let Some(TypeKind::Nominal {
                        declaration: result_declaration,
                        arguments: _,
                    }) = program.types().get(result.ty).ok()
                    else {
                        return Err(fail(
                            Some(instruction.source),
                            "native baseline struct construction requires a nominal result type",
                        ));
                    };
                    if !result_is_native_supported_struct
                        || result_declaration != declaration
                        || fields.len() > crate::native_values::MAX_NATIVE_STRUCT_FIELDS
                        || fields.iter().any(|(_, _, value)| {
                            !native_struct_field_value_supported(program, function, value)
                        })
                    {
                        return Err(fail(
                            Some(instruction.source),
                            "native baseline struct construction requires supported fields and at most 64 fields",
                        ));
                    }
                    let mut ordered_fields = fields.iter().collect::<Vec<_>>();
                    ordered_fields.sort_unstable_by_key(|(_, field_index, _)| *field_index);
                    if ordered_fields
                        .iter()
                        .enumerate()
                        .any(|(expected, (_, field_index, _))| expected != *field_index)
                    {
                        return Err(fail(
                            Some(instruction.source),
                            "native struct field indices do not match the declared layout",
                        ));
                    }
                    if let Some(slot) = inline_scalar_record_slots.get(&result.id).copied() {
                        let layout = frame_layouts.record(result.ty).ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "inline scalar record has no checked frame layout",
                            )
                        })?;
                        for (name, field_index, field_value) in ordered_fields.iter().copied() {
                            let field_layout =
                                layout.fields.get(*field_index).ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "inline scalar record field is outside its checked layout",
                                    )
                                })?;
                            if field_layout.name != *name || field_layout.type_id != field_value.ty
                            {
                                return Err(fail(
                                    Some(instruction.source),
                                    "inline scalar record field differs from its checked layout",
                                ));
                            }
                            let offset = usize::try_from(field_layout.offset_words)
                                .ok()
                                .and_then(|words| words.checked_mul(std::mem::size_of::<u64>()))
                                .and_then(|bytes| i32::try_from(bytes).ok())
                                .ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "inline scalar record field offset exceeds Cranelift range",
                                    )
                                })?;
                            let address = builder.ins().stack_addr(pointer_type, slot, offset);
                            let payload =
                                use_value(&mut builder, &value_variables, field_value.id, function)
                                    .map_err(|message| fail(Some(instruction.source), &message))?;
                            match field_layout.shape {
                                crate::native_frame_layout::NativeFrameValueShape::Scalar
                                | crate::native_frame_layout::NativeFrameValueShape::Reference => {
                                    builder.ins().store(
                                        MemFlagsData::trusted(),
                                        payload,
                                        address,
                                        0,
                                    );
                                }
                                crate::native_frame_layout::NativeFrameValueShape::Record(
                                    nested_type,
                                ) if nested_type == field_value.ty
                                    && frame_layouts.is_inline_word_record(nested_type)
                                    && frame_layouts
                                        .inline_word_types(nested_type)
                                        .is_some_and(|words| {
                                            words.len() == field_layout.width_words as usize
                                        }) =>
                                {
                                    if inline_scalar_records.contains(&field_value.id) {
                                        let source = if pointer_type == types::I64 {
                                            payload
                                        } else {
                                            builder.ins().ireduce(pointer_type, payload)
                                        };
                                        for word in 0..field_layout.width_words {
                                            let word_offset = i32::try_from(word)
                                                .ok()
                                                .and_then(|word| {
                                                    word.checked_mul(
                                                        std::mem::size_of::<u64>() as i32,
                                                    )
                                                })
                                                .ok_or_else(|| {
                                                    fail(
                                                        Some(instruction.source),
                                                        "nested inline record width exceeds Cranelift range",
                                                    )
                                                })?;
                                            let source_word = builder
                                                .ins()
                                                .iadd_imm_s(source, i64::from(word_offset));
                                            let value = builder.ins().load(
                                                types::I64,
                                                MemFlagsData::trusted(),
                                                source_word,
                                                0,
                                            );
                                            let destination_word = builder
                                                .ins()
                                                .iadd_imm_s(address, i64::from(word_offset));
                                            builder.ins().store(
                                                MemFlagsData::trusted(),
                                                value,
                                                destination_word,
                                                0,
                                            );
                                        }
                                    } else {
                                        lower_native_owner_record_into_frame(
                                            program,
                                            function,
                                            instruction.source,
                                            nested_type,
                                            payload,
                                            field_layout.offset_words as usize,
                                            slot,
                                            frame_layouts,
                                            pointer_type,
                                            module,
                                            struct_fields_id,
                                            native_context,
                                            error_block,
                                            &mut builder,
                                        )?;
                                    }
                                }
                                _ => {
                                    return Err(fail(
                                        Some(instruction.source),
                                        "inline record constructor requires checked scalar/reference fields or nested records",
                                    ));
                                }
                            }
                        }
                        let address = builder.ins().stack_addr(pointer_type, slot, 0);
                        if pointer_type == types::I64 {
                            address
                        } else {
                            builder.ins().uextend(types::I64, address)
                        }
                    } else {
                        let module_index =
                            u32::try_from(declaration.module.index()).map_err(|_| {
                                fail(
                                    Some(instruction.source),
                                    "native struct module index exceeds ABI range",
                                )
                            })?;
                        let item_index = u32::try_from(declaration.item_index).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "native struct declaration index exceeds ABI range",
                            )
                        })?;
                        let field_count = i64::try_from(fields.len()).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "native struct field count exceeds ABI range",
                            )
                        })?;
                        let field_pointer = if fields.is_empty() {
                            builder.ins().iconst(pointer_type, 0)
                        } else {
                            let byte_size = fields
                                .len()
                                .checked_mul(std::mem::size_of::<NativeStructField>())
                                .and_then(|size| u32::try_from(size).ok())
                                .ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "native struct field buffer exceeds ABI range",
                                    )
                                })?;
                            let descriptor_slot = builder.create_sized_stack_slot(
                                StackSlotData::new(StackSlotKind::ExplicitSlot, byte_size, 3),
                            );
                            for (index, (name, _, value)) in ordered_fields.iter().enumerate() {
                                let name_length = u32::try_from(name.len()).map_err(|_| {
                                    fail(
                                        Some(instruction.source),
                                        "native struct field name exceeds ABI range",
                                    )
                                })?;
                                if name.is_empty()
                                    || name.len() > MAX_NATIVE_STRUCT_FIELD_NAME_BYTES
                                {
                                    return Err(fail(
                                        Some(instruction.source),
                                        "native struct field name length is invalid",
                                    ));
                                }
                                let name_byte_size = u32::try_from(name.len()).map_err(|_| {
                                    fail(
                                        Some(instruction.source),
                                        "native struct field name exceeds Cranelift range",
                                    )
                                })?;
                                let name_slot =
                                    builder.create_sized_stack_slot(StackSlotData::new(
                                        StackSlotKind::ExplicitSlot,
                                        name_byte_size,
                                        0,
                                    ));
                                for (byte_index, byte) in name.bytes().enumerate() {
                                    let offset = i32::try_from(byte_index).map_err(|_| {
                                    fail(
                                        Some(instruction.source),
                                        "native struct field name offset exceeds Cranelift range",
                                    )
                                })?;
                                    let pointer =
                                        builder.ins().stack_addr(pointer_type, name_slot, offset);
                                    let byte = builder.ins().iconst(types::I8, i64::from(byte));
                                    builder
                                        .ins()
                                        .store(MemFlagsData::trusted(), byte, pointer, 0);
                                }
                                let name_pointer =
                                    builder.ins().stack_addr(pointer_type, name_slot, 0);
                                let field_type_id = value.ty.index();
                                let field_tag = native_value_tag_with_targets(
                                    program,
                                    function,
                                    value,
                                    function_target_values,
                                )
                                .ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "native struct field has no supported ABI value tag",
                                    )
                                })?;
                                let value = use_value(
                                    &mut builder,
                                    &value_variables,
                                    value.id,
                                    function,
                                )
                                .map_err(|message| fail(Some(instruction.source), &message))?;
                                let field_type_index =
                                    builder.ins().iconst(types::I32, i64::from(field_type_id));
                                let base = index
                                .checked_mul(std::mem::size_of::<NativeStructField>())
                                .and_then(|offset| i32::try_from(offset).ok())
                                .ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "native struct descriptor offset exceeds Cranelift range",
                                    )
                                })?;
                                let descriptor =
                                    builder
                                        .ins()
                                        .stack_addr(pointer_type, descriptor_slot, base);
                                let name_length_value =
                                    builder.ins().iconst(types::I32, i64::from(name_length));
                                let value_tag =
                                    builder.ins().iconst(types::I32, i64::from(field_tag));
                                let zero = builder.ins().iconst(types::I32, 0);
                                builder.ins().store(
                                    MemFlagsData::trusted(),
                                    name_pointer,
                                    descriptor,
                                    0,
                                );
                                builder.ins().store(
                                    MemFlagsData::trusted(),
                                    name_length_value,
                                    descriptor,
                                    8,
                                );
                                builder.ins().store(
                                    MemFlagsData::trusted(),
                                    value_tag,
                                    descriptor,
                                    12,
                                );
                                builder
                                    .ins()
                                    .store(MemFlagsData::trusted(), zero, descriptor, 16);
                                builder.ins().store(
                                    MemFlagsData::trusted(),
                                    field_type_index,
                                    descriptor,
                                    20,
                                );
                                builder
                                    .ins()
                                    .store(MemFlagsData::trusted(), value, descriptor, 24);
                            }
                            builder.ins().stack_addr(pointer_type, descriptor_slot, 0)
                        };
                        let helper = module.declare_func_in_func(struct_literal_id, builder.func);
                        let module_index_value =
                            builder.ins().iconst(types::I32, i64::from(module_index));
                        let item_index_value =
                            builder.ins().iconst(types::I32, i64::from(item_index));
                        let type_index = builder
                            .ins()
                            .iconst(types::I32, i64::from(result.ty.index()));
                        let field_count_value = builder.ins().iconst(types::I64, field_count);
                        let call = builder.ins().call(
                            helper,
                            &[
                                native_context,
                                module_index_value,
                                item_index_value,
                                type_index,
                                field_pointer,
                                field_count_value,
                            ],
                        );
                        guard_native_status(&mut builder, native_context, error_block);
                        *builder.inst_results(call).first().ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native Int struct helper returned no handle",
                            )
                        })?
                    }
                }
                CfgInstructionKind::MakeArray(elements) => {
                    let value = if is_native_generic_array(program, result.ty) {
                        let Some(TypeKind::Array(element_type)) =
                            program.types().get(result.ty).ok()
                        else {
                            return Err(fail(
                                Some(instruction.source),
                                "native value-array literal has a non-array result type",
                            ));
                        };
                        if elements.len() > crate::native_values::MAX_NATIVE_INT_ARRAY_LENGTH
                            || elements.iter().any(|element| {
                                element.ty != *element_type
                                    || native_value_tag_with_targets(
                                        program,
                                        function,
                                        element,
                                        function_target_values,
                                    )
                                    .is_none()
                            })
                        {
                            return Err(fail(
                                Some(instruction.source),
                                "native value-array literal elements must match one supported checked element type and stay within the array limit",
                            ));
                        }
                        let element_count = i64::try_from(elements.len()).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "native value-array length exceeds ABI range",
                            )
                        })?;
                        let elements_pointer = if elements.is_empty() {
                            builder.ins().iconst(pointer_type, 0)
                        } else {
                            let byte_size = elements
                                .len()
                                .checked_mul(std::mem::size_of::<VjValue>())
                                .and_then(|size| u32::try_from(size).ok())
                                .ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "native value-array element buffer exceeds ABI range",
                                    )
                                })?;
                            let slot = builder.create_sized_stack_slot(StackSlotData::new(
                                StackSlotKind::ExplicitSlot,
                                byte_size,
                                3,
                            ));
                            for (index, element) in elements.iter().enumerate() {
                                let offset = index
                                    .checked_mul(std::mem::size_of::<VjValue>())
                                    .and_then(|offset| i32::try_from(offset).ok())
                                    .ok_or_else(|| {
                                        fail(
                                            Some(instruction.source),
                                            "native value-array element offset exceeds Cranelift range",
                                        )
                                    })?;
                                let payload =
                                    use_value(&mut builder, &value_variables, element.id, function)
                                        .map_err(|message| {
                                            fail(Some(instruction.source), &message)
                                        })?;
                                let tag = native_value_tag_with_targets(
                                    program,
                                    function,
                                    element,
                                    function_target_values,
                                )
                                .expect("generic array elements were checked above");
                                let record = builder.ins().stack_addr(pointer_type, slot, offset);
                                let tag = builder.ins().iconst(types::I32, i64::from(tag));
                                let zero = builder.ins().iconst(types::I32, 0);
                                builder.ins().store(MemFlagsData::trusted(), tag, record, 0);
                                builder
                                    .ins()
                                    .store(MemFlagsData::trusted(), zero, record, 4);
                                builder
                                    .ins()
                                    .store(MemFlagsData::trusted(), payload, record, 8);
                            }
                            builder.ins().stack_addr(pointer_type, slot, 0)
                        };
                        let helper =
                            module.declare_func_in_func(value_array_literal_id, builder.func);
                        let array_type = builder
                            .ins()
                            .iconst(types::I32, i64::from(result.ty.index()));
                        let count = builder.ins().iconst(types::I64, element_count);
                        let call = builder.ins().call(
                            helper,
                            &[native_context, array_type, elements_pointer, count],
                        );
                        guard_native_status(&mut builder, native_context, error_block);
                        *builder.inst_results(call).first().ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native value-array helper returned no handle",
                            )
                        })?
                    } else if result_is_native_struct_array {
                        let Some(TypeKind::Array(element_type)) =
                            program.types().get(result.ty).ok()
                        else {
                            return Err(fail(
                                Some(instruction.source),
                                "native struct-array literal has a non-array result type",
                            ));
                        };
                        let Some(TypeKind::Nominal {
                            declaration,
                            arguments,
                        }) = program.types().get(*element_type).ok()
                        else {
                            return Err(fail(
                                Some(instruction.source),
                                "native struct-array element type is not nominal",
                            ));
                        };
                        if !arguments.is_empty()
                            || elements.len() > crate::native_values::MAX_NATIVE_INT_ARRAY_LENGTH
                            || elements.iter().any(|element| {
                                element.ty != *element_type
                                    || !is_native_supported_struct(program, element.ty)
                            })
                        {
                            return Err(fail(
                                Some(instruction.source),
                                "native baseline arrays currently support up to 4096 elements of one nongeneric Int/String-field struct type",
                            ));
                        }
                        let element_count = i64::try_from(elements.len()).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "native struct-array length exceeds ABI range",
                            )
                        })?;
                        let element_pointer = if elements.is_empty() {
                            builder.ins().iconst(pointer_type, 0)
                        } else {
                            let byte_size = elements
                                .len()
                                .checked_mul(std::mem::size_of::<VjValue>())
                                .and_then(|size| u32::try_from(size).ok())
                                .ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "native struct-array element buffer exceeds ABI range",
                                    )
                                })?;
                            let slot = builder.create_sized_stack_slot(StackSlotData::new(
                                StackSlotKind::ExplicitSlot,
                                byte_size,
                                3,
                            ));
                            for (index, element) in elements.iter().enumerate() {
                                let base = index
                                    .checked_mul(std::mem::size_of::<VjValue>())
                                    .and_then(|offset| i32::try_from(offset).ok())
                                    .ok_or_else(|| {
                                        fail(
                                            Some(instruction.source),
                                            "native struct-array element offset exceeds Cranelift range",
                                        )
                                    })?;
                                let value =
                                    use_value(&mut builder, &value_variables, element.id, function)
                                        .map_err(|message| {
                                            fail(Some(instruction.source), &message)
                                        })?;
                                let record = builder.ins().stack_addr(pointer_type, slot, base);
                                let tag = builder
                                    .ins()
                                    .iconst(types::I32, i64::from(VJ_VALUE_HEAP_HANDLE));
                                let zero = builder.ins().iconst(types::I32, 0);
                                builder.ins().store(MemFlagsData::trusted(), tag, record, 0);
                                builder
                                    .ins()
                                    .store(MemFlagsData::trusted(), zero, record, 4);
                                builder
                                    .ins()
                                    .store(MemFlagsData::trusted(), value, record, 8);
                            }
                            builder.ins().stack_addr(pointer_type, slot, 0)
                        };
                        let module_index =
                            u32::try_from(declaration.module.index()).map_err(|_| {
                                fail(
                                    Some(instruction.source),
                                    "native struct-array module index exceeds ABI range",
                                )
                            })?;
                        let item_index = u32::try_from(declaration.item_index).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "native struct-array item index exceeds ABI range",
                            )
                        })?;
                        let helper =
                            module.declare_func_in_func(struct_array_literal_id, builder.func);
                        let module_value =
                            builder.ins().iconst(types::I32, i64::from(module_index));
                        let item_value = builder.ins().iconst(types::I32, i64::from(item_index));
                        let array_type = builder
                            .ins()
                            .iconst(types::I32, i64::from(result.ty.index()));
                        let count = builder.ins().iconst(types::I64, element_count);
                        let call = builder.ins().call(
                            helper,
                            &[
                                native_context,
                                module_value,
                                item_value,
                                array_type,
                                element_pointer,
                                count,
                            ],
                        );
                        guard_native_status(&mut builder, native_context, error_block);
                        *builder.inst_results(call).first().ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native struct-array helper returned no handle",
                            )
                        })?
                    } else if result_is_native_string_array {
                        if elements.len() > crate::native_values::MAX_NATIVE_INT_ARRAY_LENGTH
                            || elements.iter().any(|element| {
                                !is_builtin(program, Some(element.ty), BuiltinType::String)
                            })
                        {
                            return Err(fail(
                                Some(instruction.source),
                                "native baseline string arrays currently support up to 4096 String elements",
                            ));
                        }
                        let element_count = i64::try_from(elements.len()).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "native String array length exceeds ABI range",
                            )
                        })?;
                        let elements_pointer = if elements.is_empty() {
                            builder.ins().iconst(pointer_type, 0)
                        } else {
                            let byte_size = elements
                                .len()
                                .checked_mul(std::mem::size_of::<VjValue>())
                                .and_then(|size| u32::try_from(size).ok())
                                .ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "native String array element buffer exceeds ABI range",
                                    )
                                })?;
                            let slot = builder.create_sized_stack_slot(StackSlotData::new(
                                StackSlotKind::ExplicitSlot,
                                byte_size,
                                3,
                            ));
                            for (index, element) in elements.iter().enumerate() {
                                let base = index
                                    .checked_mul(std::mem::size_of::<VjValue>())
                                    .and_then(|offset| i32::try_from(offset).ok())
                                    .ok_or_else(|| {
                                        fail(
                                            Some(instruction.source),
                                            "native String array element offset exceeds Cranelift range",
                                        )
                                    })?;
                                let value =
                                    use_value(&mut builder, &value_variables, element.id, function)
                                        .map_err(|message| {
                                            fail(Some(instruction.source), &message)
                                        })?;
                                let record = builder.ins().stack_addr(pointer_type, slot, base);
                                let tag = builder
                                    .ins()
                                    .iconst(types::I32, i64::from(VJ_VALUE_HEAP_HANDLE));
                                let zero = builder.ins().iconst(types::I32, 0);
                                builder.ins().store(MemFlagsData::trusted(), tag, record, 0);
                                builder
                                    .ins()
                                    .store(MemFlagsData::trusted(), zero, record, 4);
                                builder
                                    .ins()
                                    .store(MemFlagsData::trusted(), value, record, 8);
                            }
                            builder.ins().stack_addr(pointer_type, slot, 0)
                        };
                        let helper =
                            module.declare_func_in_func(string_array_literal_id, builder.func);
                        let array_type = builder
                            .ins()
                            .iconst(types::I32, i64::from(result.ty.index()));
                        let count = builder.ins().iconst(types::I64, element_count);
                        let call = builder.ins().call(
                            helper,
                            &[native_context, array_type, elements_pointer, count],
                        );
                        guard_native_status(&mut builder, native_context, error_block);
                        *builder.inst_results(call).first().ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native String-array helper returned no handle",
                            )
                        })?
                    } else {
                        if !result_is_native_int_array
                            || elements.len() > crate::native_values::MAX_NATIVE_INT_ARRAY_LENGTH
                            || elements.iter().any(|element| {
                                !is_builtin(program, Some(element.ty), BuiltinType::Int)
                            })
                        {
                            return Err(fail(
                                Some(instruction.source),
                                "native baseline array construction currently supports [Int] literals up to 4096 elements",
                            ));
                        }
                        let element_count = i64::try_from(elements.len()).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "native Int array length exceeds ABI range",
                            )
                        })?;
                        let elements_pointer = if elements.is_empty() {
                            builder.ins().iconst(pointer_type, 0)
                        } else {
                            let byte_size = elements
                                .len()
                                .checked_mul(std::mem::size_of::<VjValue>())
                                .and_then(|size| u32::try_from(size).ok())
                                .ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "native Int array element buffer exceeds ABI range",
                                    )
                                })?;
                            let slot = builder.create_sized_stack_slot(StackSlotData::new(
                                StackSlotKind::ExplicitSlot,
                                byte_size,
                                3,
                            ));
                            for (index, element) in elements.iter().enumerate() {
                                let base = index
                                .checked_mul(std::mem::size_of::<VjValue>())
                                .and_then(|offset| i32::try_from(offset).ok())
                                .ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "native Int array element offset exceeds Cranelift range",
                                    )
                                })?;
                                let value =
                                    use_value(&mut builder, &value_variables, element.id, function)
                                        .map_err(|message| {
                                            fail(Some(instruction.source), &message)
                                        })?;
                                let record_pointer =
                                    builder.ins().stack_addr(pointer_type, slot, base);
                                let tag = builder
                                    .ins()
                                    .iconst(types::I32, i64::from(crate::native_abi::VJ_VALUE_INT));
                                let zero = builder.ins().iconst(types::I32, 0);
                                builder.ins().store(
                                    MemFlagsData::trusted(),
                                    tag,
                                    record_pointer,
                                    0,
                                );
                                builder.ins().store(
                                    MemFlagsData::trusted(),
                                    zero,
                                    record_pointer,
                                    4,
                                );
                                builder.ins().store(
                                    MemFlagsData::trusted(),
                                    value,
                                    record_pointer,
                                    8,
                                );
                            }
                            builder.ins().stack_addr(pointer_type, slot, 0)
                        };
                        let helper =
                            module.declare_func_in_func(int_array_literal_id, builder.func);
                        let count_value = builder.ins().iconst(types::I64, element_count);
                        let call = builder
                            .ins()
                            .call(helper, &[native_context, elements_pointer, count_value]);
                        guard_native_status(&mut builder, native_context, error_block);
                        *builder.inst_results(call).first().ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native Int array helper returned no handle",
                            )
                        })?
                    };
                    value
                }
                CfgInstructionKind::EnumPayload {
                    value,
                    declaration,
                    variant_index,
                    payload_index,
                } => {
                    if !is_native_payload_enum(program, value.ty)
                        || !matches!(
                            program.types().get(value.ty),
                            Ok(TypeKind::Nominal { declaration: actual, .. })
                                if actual == declaration
                        )
                    {
                        return Err(fail(
                            Some(instruction.source),
                            "native enum payload access requires its checked nongeneric enum type",
                        ));
                    }
                    let expected_tag = native_value_tag(program, result.ty).ok_or_else(|| {
                        fail(
                            Some(instruction.source),
                            "native enum payload type has no supported ABI value tag",
                        )
                    })?;
                    let receiver = use_value(&mut builder, &value_variables, value.id, function)
                        .map_err(|message| fail(Some(instruction.source), &message))?;
                    let helper = module.declare_func_in_func(enum_payload_id, builder.func);
                    let type_index = builder
                        .ins()
                        .iconst(types::I32, i64::from(value.ty.index()));
                    let variant = u32::try_from(*variant_index).map_err(|_| {
                        fail(
                            Some(instruction.source),
                            "native enum variant exceeds ABI range",
                        )
                    })?;
                    let variant = builder.ins().iconst(types::I32, i64::from(variant));
                    let payload_index = u32::try_from(*payload_index).map_err(|_| {
                        fail(
                            Some(instruction.source),
                            "native enum payload index exceeds ABI range",
                        )
                    })?;
                    let payload_index = builder.ins().iconst(types::I32, i64::from(payload_index));
                    let result_type_index = builder
                        .ins()
                        .iconst(types::I32, i64::from(result.ty.index()));
                    let expected_tag = builder.ins().iconst(types::I32, i64::from(expected_tag));
                    let call = builder.ins().call(
                        helper,
                        &[
                            native_context,
                            receiver,
                            type_index,
                            variant,
                            payload_index,
                            result_type_index,
                            expected_tag,
                        ],
                    );
                    guard_native_status(&mut builder, native_context, error_block);
                    *builder.inst_results(call).first().ok_or_else(|| {
                        fail(
                            Some(instruction.source),
                            "native enum payload helper returned no value",
                        )
                    })?
                }
                CfgInstructionKind::StructField {
                    receiver,
                    name,
                    field_index,
                } => {
                    if let Some(frame_layout) = frame_layouts.record(receiver.ty) {
                        if frame_layout.fields.get(*field_index).is_none_or(|layout| {
                            layout.name != *name
                                || layout.index != *field_index
                                || layout.type_id != result.ty
                        }) {
                            return Err(fail(
                                Some(instruction.source),
                                "native struct projection does not match its checked frame layout",
                            ));
                        }
                    }
                    let function_result_has_static_targets = !is_function_type(program, result.ty)
                        || function_target_values
                            .get(&result.id)
                            .is_some_and(|targets| !targets.is_empty());
                    if !is_native_supported_struct(program, receiver.ty)
                        || native_value_tag(program, result.ty).is_none()
                        || !function_result_has_static_targets
                    {
                        return Err(fail(
                            Some(instruction.source),
                            "native baseline field access requires a supported value or a statically known function-target set",
                        ));
                    }
                    if inline_scalar_records.contains(&receiver.id) {
                        let layout = frame_layouts.record(receiver.ty).ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "inline scalar record projection has no checked frame layout",
                            )
                        })?;
                        let field_layout = layout.fields.get(*field_index).ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "inline scalar record projection is outside its checked layout",
                            )
                        })?;
                        if field_layout.name != *name || field_layout.type_id != result.ty {
                            return Err(fail(
                                Some(instruction.source),
                                "inline scalar record projection differs from its checked layout",
                            ));
                        }
                        let offset = usize::try_from(field_layout.offset_words)
                            .ok()
                            .and_then(|words| words.checked_mul(std::mem::size_of::<u64>()))
                            .and_then(|bytes| i32::try_from(bytes).ok())
                            .ok_or_else(|| {
                                fail(
                                    Some(instruction.source),
                                    "inline scalar record field offset exceeds Cranelift range",
                                )
                            })?;
                        let receiver =
                            use_value(&mut builder, &value_variables, receiver.id, function)
                                .map_err(|message| fail(Some(instruction.source), &message))?;
                        let address = if pointer_type == types::I64 {
                            receiver
                        } else {
                            builder.ins().ireduce(pointer_type, receiver)
                        };
                        let address = builder.ins().iadd_imm_s(address, i64::from(offset));
                        match field_layout.shape {
                            crate::native_frame_layout::NativeFrameValueShape::Record(type_id)
                                if type_id == result.ty
                                    && frame_layouts.is_inline_word_record(type_id) =>
                            {
                                let slot = inline_scalar_record_slots
                                    .get(&result.id)
                                    .copied()
                                    .ok_or_else(|| {
                                        fail(
                                            Some(instruction.source),
                                            "nested inline record projection has no checked stack frame",
                                        )
                                    })?;
                                let child_layout =
                                    frame_layouts.record(result.ty).ok_or_else(|| {
                                        fail(
                                            Some(instruction.source),
                                            "nested inline record projection has no checked layout",
                                        )
                                    })?;
                                if !frame_layouts.is_inline_word_record(result.ty)
                                    || child_layout.word_types.len()
                                        != child_layout.word_kinds.len()
                                {
                                    return Err(fail(
                                        Some(instruction.source),
                                        "nested inline record projection has an unsupported word shape",
                                    ));
                                }
                                let destination = builder.ins().stack_addr(pointer_type, slot, 0);
                                for word_index in 0..child_layout.word_kinds.len() {
                                    let offset = word_index
                                        .checked_mul(std::mem::size_of::<u64>())
                                        .and_then(|bytes| i32::try_from(bytes).ok())
                                        .ok_or_else(|| {
                                            fail(
                                                Some(instruction.source),
                                                "nested inline record projection exceeds Cranelift range",
                                            )
                                        })?;
                                    let word = builder.ins().load(
                                        types::I64,
                                        MemFlagsData::trusted(),
                                        address,
                                        offset,
                                    );
                                    builder.ins().store(
                                        MemFlagsData::trusted(),
                                        word,
                                        destination,
                                        offset,
                                    );
                                }
                                let destination = if pointer_type == types::I64 {
                                    destination
                                } else {
                                    builder.ins().uextend(types::I64, destination)
                                };
                                destination
                            }
                            crate::native_frame_layout::NativeFrameValueShape::Scalar
                            | crate::native_frame_layout::NativeFrameValueShape::Reference => {
                                builder
                                    .ins()
                                    .load(types::I64, MemFlagsData::trusted(), address, 0)
                            }
                            crate::native_frame_layout::NativeFrameValueShape::Tagged
                                if field_layout.width_words == 2
                                    && is_native_optional_string(program, result.ty) =>
                            {
                                let payload_address = builder.ins().iadd_imm_s(
                                    address,
                                    i64::try_from(std::mem::size_of::<u64>()).map_err(|_| {
                                        fail(
                                            Some(instruction.source),
                                            "tagged field payload offset exceeds Cranelift range",
                                        )
                                    })?,
                                );
                                builder.ins().load(
                                    types::I64,
                                    MemFlagsData::trusted(),
                                    payload_address,
                                    0,
                                )
                            }
                            _ => {
                                return Err(fail(
                                    Some(instruction.source),
                                    "inline record projection has a non-scalar checked frame shape",
                                ));
                            }
                        }
                    } else {
                        let receiver_type_index = receiver.ty.index();
                        let Some(TypeKind::Nominal {
                            declaration,
                            arguments: _,
                        }) = program.types().get(receiver.ty).ok()
                        else {
                            return Err(fail(
                                Some(instruction.source),
                                "native struct field receiver is not nominal",
                            ));
                        };
                        let module_index =
                            u32::try_from(declaration.module.index()).map_err(|_| {
                                fail(
                                    Some(instruction.source),
                                    "native struct module index exceeds ABI range",
                                )
                            })?;
                        let item_index = u32::try_from(declaration.item_index).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "native struct declaration index exceeds ABI range",
                            )
                        })?;
                        let field_index_abi = u32::try_from(*field_index).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "native struct field index exceeds ABI range",
                            )
                        })?;
                        let receiver =
                            use_value(&mut builder, &value_variables, receiver.id, function)
                                .map_err(|message| fail(Some(instruction.source), &message))?;
                        let helper = module.declare_func_in_func(struct_field_id, builder.func);
                        let module_index_value =
                            builder.ins().iconst(types::I32, i64::from(module_index));
                        let item_index_value =
                            builder.ins().iconst(types::I32, i64::from(item_index));
                        let type_index = builder
                            .ins()
                            .iconst(types::I32, i64::from(receiver_type_index));
                        let field_type_index = builder
                            .ins()
                            .iconst(types::I32, i64::from(result.ty.index()));
                        let field_index =
                            builder.ins().iconst(types::I32, i64::from(field_index_abi));
                        let call = builder.ins().call(
                            helper,
                            &[
                                native_context,
                                receiver,
                                module_index_value,
                                item_index_value,
                                type_index,
                                field_type_index,
                                field_index,
                            ],
                        );
                        guard_native_status(&mut builder, native_context, error_block);
                        *builder.inst_results(call).first().ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native struct field helper returned no value",
                            )
                        })?
                    }
                }
                CfgInstructionKind::StructSet {
                    slot,
                    name,
                    field_index,
                    value,
                } => {
                    #[cfg(not(feature = "solution-native-baseline"))]
                    return Err(fail(
                        Some(instruction.source),
                        "this native backend does not support nominal struct field assignment",
                    ));
                    #[cfg(feature = "solution-native-baseline")]
                    {
                        let local = function
                            .locals
                            .iter()
                            .find(|local| local.slot == *slot)
                            .ok_or_else(|| {
                                fail(
                                    Some(instruction.source),
                                    "native struct assignment local has no checked type",
                                )
                            })?;
                        if !is_native_supported_struct(program, local.ty)
                            || name.is_empty()
                            || name.len() > MAX_NATIVE_STRUCT_FIELD_NAME_BYTES
                        {
                            return Err(fail(
                                Some(instruction.source),
                                "native struct assignment requires a supported nominal local and a valid field name",
                            ));
                        }
                        let Some(TypeKind::Nominal {
                            declaration,
                            arguments: _,
                        }) = program.types().get(local.ty).ok()
                        else {
                            return Err(fail(
                                Some(instruction.source),
                                "native struct assignment local is not nominal",
                            ));
                        };
                        let value_tag = native_value_tag(program, value.ty).ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native struct assignment value has no supported ABI tag",
                            )
                        })?;
                        let module_index =
                            u32::try_from(declaration.module.index()).map_err(|_| {
                                fail(
                                    Some(instruction.source),
                                    "native struct module index exceeds ABI range",
                                )
                            })?;
                        let item_index = u32::try_from(declaration.item_index).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "native struct declaration index exceeds ABI range",
                            )
                        })?;
                        let field_index_usize = *field_index;
                        let field_index = u32::try_from(field_index_usize).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "native struct field index exceeds ABI range",
                            )
                        })?;
                        let struct_variable =
                            local_variables.get(slot.0).copied().ok_or_else(|| {
                                fail(
                                    Some(instruction.source),
                                    "native struct assignment local slot is invalid",
                                )
                            })?;
                        if inline_record_selection.locals.contains_key(slot) {
                            if shared_cell_slots.contains(&slot.0) {
                                return Err(fail(
                                    Some(instruction.source),
                                    "shared-cell struct locals cannot use an inline frame",
                                ));
                            }
                            let layout = frame_layouts.record(local.ty).ok_or_else(|| {
                                fail(
                                    Some(instruction.source),
                                    "inline struct assignment has no checked frame layout",
                                )
                            })?;
                            let field = layout.fields.get(field_index_usize).ok_or_else(|| {
                                fail(
                                    Some(instruction.source),
                                    "inline struct assignment field is outside its layout",
                                )
                            })?;
                            if !frame_layouts.is_flat_inline_record(local.ty)
                                || field.name != *name
                                || field.index != field_index_usize
                                || field.type_id != value.ty
                            {
                                return Err(fail(
                                    Some(instruction.source),
                                    "inline struct assignment differs from its checked frame contract",
                                ));
                            }
                            let offset = usize::try_from(field.offset_words)
                                .ok()
                                .and_then(|words| words.checked_mul(std::mem::size_of::<u64>()))
                                .and_then(|bytes| i32::try_from(bytes).ok())
                                .ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "inline struct field offset exceeds Cranelift range",
                                    )
                                })?;
                            let frame = builder.use_var(struct_variable);
                            let frame = if pointer_type == types::I64 {
                                frame
                            } else {
                                builder.ins().ireduce(pointer_type, frame)
                            };
                            let address = builder.ins().iadd_imm_s(frame, i64::from(offset));
                            let replacement =
                                use_value(&mut builder, &value_variables, value.id, function)
                                    .map_err(|message| fail(Some(instruction.source), &message))?;
                            builder
                                .ins()
                                .store(MemFlagsData::trusted(), replacement, address, 0);
                            replacement
                        } else {
                            let struct_payload =
                                if shared_cell_slots.contains(&slot.0) {
                                    let initialized =
                                        builder.use_var(shared_cell_initialized[&slot.0]);
                                    let has_cell =
                                        builder.ins().icmp_imm_s(IntCC::NotEqual, initialized, 0);
                                    let cell_block = builder.create_block();
                                    let local_block = builder.create_block();
                                    let merge_block = builder.create_block();
                                    builder.append_block_param(merge_block, types::I64);
                                    builder
                                        .ins()
                                        .brif(has_cell, cell_block, &[], local_block, &[]);

                                    builder.switch_to_block(cell_block);
                                    let cell = builder.use_var(shared_cell_handles[&slot.0]);
                                    let type_index = builder
                                        .ins()
                                        .iconst(types::I32, i64::from(local.ty.index()));
                                    let helper =
                                        module.declare_func_in_func(cell_load_id, builder.func);
                                    let call = builder
                                        .ins()
                                        .call(helper, &[native_context, cell, type_index]);
                                    guard_native_status(&mut builder, native_context, error_block);
                                    let cell_value =
                                builder.inst_results(call).first().copied().ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "native struct assignment cell load returned no value",
                                    )
                                })?;
                                    builder
                                        .ins()
                                        .jump(merge_block, &[BlockArg::Value(cell_value)]);

                                    builder.switch_to_block(local_block);
                                    let local_value = builder.use_var(struct_variable);
                                    builder
                                        .ins()
                                        .jump(merge_block, &[BlockArg::Value(local_value)]);

                                    builder.switch_to_block(merge_block);
                                    builder.block_params(merge_block)[0]
                                } else {
                                    builder.use_var(struct_variable)
                                };
                            let value_payload =
                                use_value(&mut builder, &value_variables, value.id, function)
                                    .map_err(|message| fail(Some(instruction.source), &message))?;
                            let helper = module.declare_func_in_func(struct_set_id, builder.func);
                            let module_index =
                                builder.ins().iconst(types::I32, i64::from(module_index));
                            let item_index =
                                builder.ins().iconst(types::I32, i64::from(item_index));
                            let type_index = builder
                                .ins()
                                .iconst(types::I32, i64::from(local.ty.index()));
                            let field_type_index = builder
                                .ins()
                                .iconst(types::I32, i64::from(value.ty.index()));
                            let field_index =
                                builder.ins().iconst(types::I32, i64::from(field_index));
                            let value_tag = builder.ins().iconst(types::I32, i64::from(value_tag));
                            let call = builder.ins().call(
                                helper,
                                &[
                                    native_context,
                                    struct_payload,
                                    module_index,
                                    item_index,
                                    type_index,
                                    field_type_index,
                                    field_index,
                                    value_tag,
                                    value_payload,
                                ],
                            );
                            guard_native_status(&mut builder, native_context, error_block);
                            let updated_struct =
                            builder.inst_results(call).first().copied().ok_or_else(|| {
                                fail(
                                    Some(instruction.source),
                                    "native struct assignment helper returned no updated struct",
                                )
                            })?;
                            if shared_cell_slots.contains(&slot.0) {
                                let value_tag =
                                native_value_tag(program, local.ty).ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "native shared struct assignment has no supported ABI tag",
                                    )
                                })?;
                                let initialized = builder.use_var(shared_cell_initialized[&slot.0]);
                                let has_cell =
                                    builder.ins().icmp_imm_s(IntCC::NotEqual, initialized, 0);
                                let cell_block = builder.create_block();
                                let local_block = builder.create_block();
                                let merge_block = builder.create_block();
                                builder
                                    .ins()
                                    .brif(has_cell, cell_block, &[], local_block, &[]);

                                builder.switch_to_block(cell_block);
                                let cell = builder.use_var(shared_cell_handles[&slot.0]);
                                let type_index = builder
                                    .ins()
                                    .iconst(types::I32, i64::from(local.ty.index()));
                                let value_tag =
                                    builder.ins().iconst(types::I32, i64::from(value_tag));
                                let helper =
                                    module.declare_func_in_func(cell_store_id, builder.func);
                                let call = builder.ins().call(
                                    helper,
                                    &[native_context, cell, type_index, value_tag, updated_struct],
                                );
                                guard_native_status(&mut builder, native_context, error_block);
                                if builder.inst_results(call).is_empty() {
                                    return Err(fail(
                                        Some(instruction.source),
                                        "native shared struct assignment store returned no status",
                                    ));
                                }
                                builder.ins().jump(merge_block, &[]);

                                builder.switch_to_block(local_block);
                                builder.def_var(struct_variable, updated_struct);
                                builder.ins().jump(merge_block, &[]);
                                builder.switch_to_block(merge_block);
                            } else {
                                builder.def_var(struct_variable, updated_struct);
                            }
                            value_payload
                        }
                    }
                }
                CfgInstructionKind::StructReplace {
                    receiver,
                    name,
                    field_index,
                    field_type,
                    value,
                } => {
                    #[cfg(not(feature = "solution-native-baseline"))]
                    return Err(fail(
                        Some(instruction.source),
                        "this native backend does not support nominal struct field replacement",
                    ));
                    #[cfg(feature = "solution-native-baseline")]
                    {
                        if !is_native_supported_struct(program, receiver.ty)
                            || !is_native_supported_struct(program, result.ty)
                            || receiver.ty != result.ty
                            || name.is_empty()
                            || name.len() > MAX_NATIVE_STRUCT_FIELD_NAME_BYTES
                            || native_value_tag(program, *field_type).is_none()
                        {
                            return Err(fail(
                                Some(instruction.source),
                                "native struct replacement requires a supported nominal value and a valid field contract",
                            ));
                        }
                        let Some(TypeKind::Nominal {
                            declaration,
                            arguments: _,
                        }) = program.types().get(receiver.ty).ok()
                        else {
                            return Err(fail(
                                Some(instruction.source),
                                "native struct replacement receiver is not nominal",
                            ));
                        };
                        if let Some(destination_slot) =
                            inline_scalar_record_slots.get(&result.id).copied()
                        {
                            if !frame_layouts.is_inline_word_record(receiver.ty) {
                                return Err(fail(
                                    Some(instruction.source),
                                    "inline record replacement requires a checked word frame layout",
                                ));
                            }
                            let layout = frame_layouts.record(receiver.ty).ok_or_else(|| {
                                fail(
                                    Some(instruction.source),
                                    "inline record replacement has no checked frame layout",
                                )
                            })?;
                            let field = layout.fields.get(*field_index).ok_or_else(|| {
                                fail(
                                    Some(instruction.source),
                                    "inline record replacement field is outside its layout",
                                )
                            })?;
                            let field_end = field.offset_words.checked_add(field.width_words);
                            let Some(field_end_words) = field_end else {
                                return Err(fail(
                                    Some(instruction.source),
                                    "inline record replacement field range overflows",
                                ));
                            };
                            let replacement_shape_valid = match field.shape {
                                crate::native_frame_layout::NativeFrameValueShape::Scalar
                                | crate::native_frame_layout::NativeFrameValueShape::Reference => {
                                    field.width_words == 1
                                }
                                crate::native_frame_layout::NativeFrameValueShape::Record(
                                    type_id,
                                ) => {
                                    type_id == *field_type
                                        && frame_layouts.is_inline_word_record(type_id)
                                        && frame_layouts.record(type_id).is_some_and(|nested| {
                                            usize::try_from(field.width_words).ok()
                                                == Some(nested.word_kinds.len())
                                        })
                                }
                                crate::native_frame_layout::NativeFrameValueShape::Tagged => false,
                            };
                            if layout.word_types.len() != layout.word_kinds.len()
                                || field.name != *name
                                || field.index != *field_index
                                || field.type_id != *field_type
                                || *field_type != value.ty
                                || !replacement_shape_valid
                                || usize::try_from(field_end_words)
                                    .map_or(true, |end| end > layout.word_kinds.len())
                                || layout.word_kinds.iter().any(|kind| {
                                    !matches!(
                                        kind,
                                        crate::native_frame_layout::NativeFrameWordKind::Scalar
                                            | crate::native_frame_layout::NativeFrameWordKind::Reference
                                    )
                                })
                            {
                                return Err(fail(
                                    Some(instruction.source),
                                    "inline record replacement differs from its checked field contract",
                                ));
                            }
                            let source_payload =
                                use_value(&mut builder, &value_variables, receiver.id, function)
                                    .map_err(|message| fail(Some(instruction.source), &message))?;
                            let source_address = if pointer_type == types::I64 {
                                source_payload
                            } else {
                                builder.ins().ireduce(pointer_type, source_payload)
                            };
                            let replacement =
                                use_value(&mut builder, &value_variables, value.id, function)
                                    .map_err(|message| fail(Some(instruction.source), &message))?;
                            let replacement_address = if matches!(
                                field.shape,
                                crate::native_frame_layout::NativeFrameValueShape::Record(_)
                            ) {
                                Some(if pointer_type == types::I64 {
                                    replacement
                                } else {
                                    builder.ins().ireduce(pointer_type, replacement)
                                })
                            } else {
                                None
                            };
                            let field_start =
                                usize::try_from(field.offset_words).map_err(|_| {
                                    fail(
                                        Some(instruction.source),
                                        "inline record field offset exceeds host range",
                                    )
                                })?;
                            let field_end = usize::try_from(field_end_words).map_err(|_| {
                                fail(
                                    Some(instruction.source),
                                    "inline record field range exceeds host range",
                                )
                            })?;
                            for word_index in 0..layout.word_kinds.len() {
                                let offset = word_index
                                    .checked_mul(std::mem::size_of::<u64>())
                                    .and_then(|bytes| i32::try_from(bytes).ok())
                                    .ok_or_else(|| {
                                        fail(
                                            Some(instruction.source),
                                            "inline record word offset exceeds Cranelift range",
                                        )
                                    })?;
                                let in_replacement = (field_start..field_end).contains(&word_index);
                                let payload = if in_replacement && replacement_address.is_none() {
                                    replacement
                                } else if let (true, Some(replacement_address)) =
                                    (in_replacement, replacement_address)
                                {
                                    let relative_word = word_index - field_start;
                                    let nested_offset = relative_word
                                        .checked_mul(std::mem::size_of::<u64>())
                                        .and_then(|bytes| i32::try_from(bytes).ok())
                                        .ok_or_else(|| {
                                            fail(
                                                Some(instruction.source),
                                                "nested replacement offset exceeds Cranelift range",
                                            )
                                        })?;
                                    let nested_address = builder
                                        .ins()
                                        .iadd_imm_s(replacement_address, i64::from(nested_offset));
                                    builder.ins().load(
                                        types::I64,
                                        MemFlagsData::trusted(),
                                        nested_address,
                                        0,
                                    )
                                } else {
                                    let address =
                                        builder.ins().iadd_imm_s(source_address, i64::from(offset));
                                    builder.ins().load(
                                        types::I64,
                                        MemFlagsData::trusted(),
                                        address,
                                        0,
                                    )
                                };
                                let target = builder.ins().stack_addr(
                                    pointer_type,
                                    destination_slot,
                                    offset,
                                );
                                builder
                                    .ins()
                                    .store(MemFlagsData::trusted(), payload, target, 0);
                            }
                            let address =
                                builder.ins().stack_addr(pointer_type, destination_slot, 0);
                            if pointer_type == types::I64 {
                                address
                            } else {
                                builder.ins().uextend(types::I64, address)
                            }
                        } else {
                            let value_tag =
                                native_value_tag(program, *field_type).ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "native struct replacement value has no supported ABI tag",
                                    )
                                })?;
                            let module_index =
                                u32::try_from(declaration.module.index()).map_err(|_| {
                                    fail(
                                        Some(instruction.source),
                                        "native struct module index exceeds ABI range",
                                    )
                                })?;
                            let item_index =
                                u32::try_from(declaration.item_index).map_err(|_| {
                                    fail(
                                        Some(instruction.source),
                                        "native struct declaration index exceeds ABI range",
                                    )
                                })?;
                            let field_index = u32::try_from(*field_index).map_err(|_| {
                                fail(
                                    Some(instruction.source),
                                    "native struct field index exceeds ABI range",
                                )
                            })?;
                            let receiver_payload =
                                use_value(&mut builder, &value_variables, receiver.id, function)
                                    .map_err(|message| fail(Some(instruction.source), &message))?;
                            let value_payload =
                                use_value(&mut builder, &value_variables, value.id, function)
                                    .map_err(|message| fail(Some(instruction.source), &message))?;
                            let helper = module.declare_func_in_func(struct_set_id, builder.func);
                            let module_index_value =
                                builder.ins().iconst(types::I32, i64::from(module_index));
                            let item_index_value =
                                builder.ins().iconst(types::I32, i64::from(item_index));
                            let type_index = builder
                                .ins()
                                .iconst(types::I32, i64::from(receiver.ty.index()));
                            let field_type_index = builder
                                .ins()
                                .iconst(types::I32, i64::from(field_type.index()));
                            let field_index =
                                builder.ins().iconst(types::I32, i64::from(field_index));
                            let value_tag_value =
                                builder.ins().iconst(types::I32, i64::from(value_tag));
                            let call = builder.ins().call(
                                helper,
                                &[
                                    native_context,
                                    receiver_payload,
                                    module_index_value,
                                    item_index_value,
                                    type_index,
                                    field_type_index,
                                    field_index,
                                    value_tag_value,
                                    value_payload,
                                ],
                            );
                            guard_native_status(&mut builder, native_context, error_block);
                            *builder.inst_results(call).first().ok_or_else(|| {
                                fail(
                                    Some(instruction.source),
                                    "native struct replacement helper returned no value",
                                )
                            })?
                        }
                    }
                }
                CfgInstructionKind::ArrayLength(receiver) => {
                    if !result_is_int
                        || (!is_native_int_array(program, receiver.ty)
                            && !is_native_string_array(program, receiver.ty)
                            && !is_native_function_array(program, receiver.ty)
                            && !is_native_struct_array(program, receiver.ty)
                            && !is_native_generic_array(program, receiver.ty))
                    {
                        return Err(fail(
                            Some(instruction.source),
                            "native array length requires a supported array and Int result",
                        ));
                    }
                    let array = use_value(&mut builder, &value_variables, receiver.id, function)
                        .map_err(|message| fail(Some(instruction.source), &message))?;
                    let helper = module.declare_func_in_func(array_length_id, builder.func);
                    let array_type = builder
                        .ins()
                        .iconst(types::I32, i64::from(receiver.ty.index()));
                    let call = builder
                        .ins()
                        .call(helper, &[native_context, array, array_type]);
                    guard_native_status(&mut builder, native_context, error_block);
                    *builder.inst_results(call).first().ok_or_else(|| {
                        fail(
                            Some(instruction.source),
                            "native array-length helper returned no value",
                        )
                    })?
                }
                CfgInstructionKind::Index { receiver, index } => {
                    if is_native_struct_array(program, receiver.ty) {
                        let TypeKind::Array(element_type) =
                            program.types().get(receiver.ty).unwrap()
                        else {
                            unreachable!("native struct-array predicate checked the receiver");
                        };
                        if *element_type != result.ty
                            || !is_builtin(program, Some(index.ty), BuiltinType::Int)
                            || !is_native_supported_struct(program, result.ty)
                        {
                            return Err(fail(
                                Some(instruction.source),
                                "native struct-array indexing requires an Int index and its exact nominal element type",
                            ));
                        }
                        let array =
                            use_value(&mut builder, &value_variables, receiver.id, function)
                                .map_err(|message| fail(Some(instruction.source), &message))?;
                        let index = use_value(&mut builder, &value_variables, index.id, function)
                            .map_err(|message| fail(Some(instruction.source), &message))?;
                        let helper =
                            module.declare_func_in_func(struct_array_index_id, builder.func);
                        let array_type = builder
                            .ins()
                            .iconst(types::I32, i64::from(receiver.ty.index()));
                        let call = builder
                            .ins()
                            .call(helper, &[native_context, array, index, array_type]);
                        guard_native_status(&mut builder, native_context, error_block);
                        *builder.inst_results(call).first().ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native struct-array index helper returned no handle",
                            )
                        })?
                    } else if is_native_string_array(program, receiver.ty) {
                        if !is_builtin(program, Some(index.ty), BuiltinType::Int)
                            || !result_is_string
                        {
                            return Err(fail(
                                Some(instruction.source),
                                "native String-array indexing requires an Int index and String result",
                            ));
                        }
                        let array =
                            use_value(&mut builder, &value_variables, receiver.id, function)
                                .map_err(|message| fail(Some(instruction.source), &message))?;
                        let index = use_value(&mut builder, &value_variables, index.id, function)
                            .map_err(|message| fail(Some(instruction.source), &message))?;
                        let helper =
                            module.declare_func_in_func(string_array_index_id, builder.func);
                        let array_type = builder
                            .ins()
                            .iconst(types::I32, i64::from(receiver.ty.index()));
                        let call = builder
                            .ins()
                            .call(helper, &[native_context, array, index, array_type]);
                        guard_native_status(&mut builder, native_context, error_block);
                        *builder.inst_results(call).first().ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native String-array index helper returned no handle",
                            )
                        })?
                    } else if is_native_generic_array(program, receiver.ty) {
                        let Ok(TypeKind::Array(element_type)) = program.types().get(receiver.ty)
                        else {
                            unreachable!("native generic-array predicate checked the receiver");
                        };
                        if *element_type != result.ty
                            || !is_builtin(program, Some(index.ty), BuiltinType::Int)
                            || native_value_tag(program, result.ty).is_none()
                        {
                            return Err(fail(
                                Some(instruction.source),
                                "native value-array indexing requires an Int index and its exact checked element type",
                            ));
                        }
                        let array =
                            use_value(&mut builder, &value_variables, receiver.id, function)
                                .map_err(|message| fail(Some(instruction.source), &message))?;
                        let index = use_value(&mut builder, &value_variables, index.id, function)
                            .map_err(|message| fail(Some(instruction.source), &message))?;
                        let helper =
                            module.declare_func_in_func(value_array_index_id, builder.func);
                        let array_type = builder
                            .ins()
                            .iconst(types::I32, i64::from(receiver.ty.index()));
                        let call = builder
                            .ins()
                            .call(helper, &[native_context, array, index, array_type]);
                        guard_native_status(&mut builder, native_context, error_block);
                        *builder.inst_results(call).first().ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native value-array index helper returned no value",
                            )
                        })?
                    } else {
                        if !is_native_int_array(program, receiver.ty)
                            || !is_builtin(program, Some(index.ty), BuiltinType::Int)
                            || !result_is_int
                        {
                            return Err(fail(
                                Some(instruction.source),
                                "native baseline indexing currently supports Int indexes into [Int]",
                            ));
                        }
                        let receiver =
                            use_value(&mut builder, &value_variables, receiver.id, function)
                                .map_err(|message| fail(Some(instruction.source), &message))?;
                        let index = use_value(&mut builder, &value_variables, index.id, function)
                            .map_err(|message| fail(Some(instruction.source), &message))?;
                        let helper = module.declare_func_in_func(int_array_index_id, builder.func);
                        let call = builder
                            .ins()
                            .call(helper, &[native_context, receiver, index]);
                        guard_native_status(&mut builder, native_context, error_block);
                        *builder.inst_results(call).first().ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native Int array index helper returned no value",
                            )
                        })?
                    }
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
                CfgInstructionKind::OptionalUnwrap(operand) => {
                    let Some(result) = instruction.result else {
                        return Err(fail(
                            Some(instruction.source),
                            "native Optional unwrap has no result type",
                        ));
                    };
                    if native_optional_heap_inner_type(program, operand.ty) == Some(result.ty) {
                        use_value(&mut builder, &value_variables, operand.id, function)
                            .map_err(|message| fail(Some(instruction.source), &message))?
                    } else if is_native_optional_int(program, operand.ty)
                        && is_builtin(program, Some(result.ty), BuiltinType::Int)
                    {
                        let optional =
                            use_value(&mut builder, &value_variables, operand.id, function)
                                .map_err(|message| fail(Some(instruction.source), &message))?;
                        let helper =
                            module.declare_func_in_func(optional_int_unwrap_id, builder.func);
                        let call = builder.ins().call(helper, &[native_context, optional]);
                        guard_native_status(&mut builder, native_context, error_block);
                        *builder.inst_results(call).first().ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native Optional<Int> unwrap helper returned no value",
                            )
                        })?
                    } else {
                        return Err(fail(
                            Some(instruction.source),
                            "native baseline cannot unwrap this optional representation",
                        ));
                    }
                }
                CfgInstructionKind::OptionalIntWrap(operand) => {
                    let Some(result) = instruction.result else {
                        return Err(fail(
                            Some(instruction.source),
                            "native Optional<Int> wrap has no result type",
                        ));
                    };
                    if !is_builtin(program, Some(operand.ty), BuiltinType::Int)
                        || !is_native_optional_int(program, result.ty)
                    {
                        return Err(fail(
                            Some(instruction.source),
                            "native Optional<Int> wrap requires an Int operand and Optional<Int> result",
                        ));
                    }
                    let value = use_value(&mut builder, &value_variables, operand.id, function)
                        .map_err(|message| fail(Some(instruction.source), &message))?;
                    let helper = module.declare_func_in_func(optional_int_wrap_id, builder.func);
                    let call = builder.ins().call(helper, &[native_context, value]);
                    guard_native_status(&mut builder, native_context, error_block);
                    *builder.inst_results(call).first().ok_or_else(|| {
                        fail(
                            Some(instruction.source),
                            "native Optional<Int> wrap helper returned no handle",
                        )
                    })?
                }
                CfgInstructionKind::Binary {
                    operator,
                    left,
                    right,
                } => {
                    let string_concatenation = operator == "+"
                        && result_is_string
                        && is_builtin(program, Some(left.ty), BuiltinType::String)
                        && is_builtin(program, Some(right.ty), BuiltinType::String);
                    if string_concatenation {
                        let left = use_value(&mut builder, &value_variables, left.id, function)
                            .map_err(|message| fail(Some(instruction.source), &message))?;
                        let right = use_value(&mut builder, &value_variables, right.id, function)
                            .map_err(|message| fail(Some(instruction.source), &message))?;
                        let helper = module.declare_func_in_func(string_concat_id, builder.func);
                        let call = builder.ins().call(helper, &[native_context, left, right]);
                        guard_native_status(&mut builder, native_context, error_block);
                        *builder.inst_results(call).first().ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native String-concatenation helper returned no handle",
                            )
                        })?
                    } else {
                        let optional_null_comparison = result_is_bool
                            && matches!(operator.as_str(), "==" | "!=")
                            && ((is_native_optional_heap_value(program, left.ty)
                                && native_value_tag_with_targets(
                                    program,
                                    function,
                                    right,
                                    function_target_values,
                                ) == Some(VJ_VALUE_NULL))
                                || (is_native_optional_heap_value(program, right.ty)
                                    && native_value_tag_with_targets(
                                        program,
                                        function,
                                        left,
                                        function_target_values,
                                    ) == Some(VJ_VALUE_NULL)));
                        if optional_null_comparison {
                            let optional = if is_native_optional_heap_value(program, left.ty) {
                                left
                            } else {
                                right
                            };
                            let value =
                                use_value(&mut builder, &value_variables, optional.id, function)
                                    .map_err(|message| fail(Some(instruction.source), &message))?;
                            let condition = if operator == "==" {
                                IntCC::Equal
                            } else {
                                IntCC::NotEqual
                            };
                            let comparison = builder.ins().icmp_imm_s(condition, value, 0);
                            builder.ins().uextend(types::I64, comparison)
                        } else if result_is_bool
                            && matches!(operator.as_str(), "==" | "!=" | "<" | ">" | "<=" | ">=")
                            && is_builtin(program, Some(left.ty), BuiltinType::String)
                            && is_builtin(program, Some(right.ty), BuiltinType::String)
                        {
                            let left = use_value(&mut builder, &value_variables, left.id, function)
                                .map_err(|message| fail(Some(instruction.source), &message))?;
                            let right =
                                use_value(&mut builder, &value_variables, right.id, function)
                                    .map_err(|message| fail(Some(instruction.source), &message))?;
                            let helper =
                                module.declare_func_in_func(string_compare_id, builder.func);
                            let call = builder.ins().call(helper, &[native_context, left, right]);
                            guard_native_status(&mut builder, native_context, error_block);
                            let ordering =
                                *builder.inst_results(call).first().ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "native String comparison helper returned no value",
                                    )
                                })?;
                            let condition = match operator.as_str() {
                                "==" => IntCC::Equal,
                                "!=" => IntCC::NotEqual,
                                "<" => IntCC::SignedLessThan,
                                ">" => IntCC::SignedGreaterThan,
                                "<=" => IntCC::SignedLessThanOrEqual,
                                ">=" => IntCC::SignedGreaterThanOrEqual,
                                _ => unreachable!("String comparison operator was checked"),
                            };
                            let comparison = builder.ins().icmp_imm_s(condition, ordering, 0);
                            builder.ins().uextend(types::I64, comparison)
                        } else if result_is_bool
                            && matches!(operator.as_str(), "==" | "!=")
                            && is_builtin(program, Some(left.ty), BuiltinType::Bool)
                            && is_builtin(program, Some(right.ty), BuiltinType::Bool)
                        {
                            let left = use_value(&mut builder, &value_variables, left.id, function)
                                .map_err(|message| fail(Some(instruction.source), &message))?;
                            let right =
                                use_value(&mut builder, &value_variables, right.id, function)
                                    .map_err(|message| fail(Some(instruction.source), &message))?;
                            let condition = if operator == "==" {
                                IntCC::Equal
                            } else {
                                IntCC::NotEqual
                            };
                            let comparison = builder.ins().icmp(condition, left, right);
                            builder.ins().uextend(types::I64, comparison)
                        } else {
                            let float_operands =
                                is_builtin(program, Some(left.ty), BuiltinType::Float)
                                    && is_builtin(program, Some(right.ty), BuiltinType::Float);
                            if float_operands
                                && result_is_bool
                                && matches!(
                                    operator.as_str(),
                                    "==" | "!=" | "<" | ">" | "<=" | ">="
                                )
                            {
                                let left =
                                    use_value(&mut builder, &value_variables, left.id, function)
                                        .map_err(|message| {
                                            fail(Some(instruction.source), &message)
                                        })?;
                                let right = use_value(
                                    &mut builder,
                                    &value_variables,
                                    right.id,
                                    function,
                                )
                                .map_err(|message| fail(Some(instruction.source), &message))?;
                                let flags =
                                    MemFlagsData::new().with_endianness(module.isa().endianness());
                                let left = builder.ins().bitcast(types::F64, flags, left);
                                let right = builder.ins().bitcast(types::F64, flags, right);
                                let condition = match operator.as_str() {
                                    "==" => FloatCC::Equal,
                                    "!=" => FloatCC::NotEqual,
                                    "<" => FloatCC::LessThan,
                                    ">" => FloatCC::GreaterThan,
                                    "<=" => FloatCC::LessThanOrEqual,
                                    ">=" => FloatCC::GreaterThanOrEqual,
                                    _ => unreachable!("float comparison operator was checked"),
                                };
                                let comparison = builder.ins().fcmp(condition, left, right);
                                builder.ins().uextend(types::I64, comparison)
                            } else if float_operands
                                && result_is_float
                                && matches!(operator.as_str(), "+" | "-" | "*" | "/")
                            {
                                let left =
                                    use_value(&mut builder, &value_variables, left.id, function)
                                        .map_err(|message| {
                                            fail(Some(instruction.source), &message)
                                        })?;
                                let right = use_value(
                                    &mut builder,
                                    &value_variables,
                                    right.id,
                                    function,
                                )
                                .map_err(|message| fail(Some(instruction.source), &message))?;
                                let flags =
                                    MemFlagsData::new().with_endianness(module.isa().endianness());
                                let left = builder.ins().bitcast(types::F64, flags, left);
                                let right = builder.ins().bitcast(types::F64, flags, right);
                                let result = match operator.as_str() {
                                    "+" => builder.ins().fadd(left, right),
                                    "-" => builder.ins().fsub(left, right),
                                    "*" => builder.ins().fmul(left, right),
                                    "/" => builder.ins().fdiv(left, right),
                                    _ => unreachable!("float operator was checked"),
                                };
                                builder.ins().bitcast(types::I64, flags, result)
                            } else {
                                let int_operands =
                                    is_builtin(program, Some(left.ty), BuiltinType::Int)
                                        && is_builtin(program, Some(right.ty), BuiltinType::Int);
                                if !int_operands {
                                    return Err(fail(
                                        Some(instruction.source),
                                        &format!(
                                            "native baseline does not support binary operator {operator:?} for checked operand types {:?} and {:?}",
                                            program.types().get(left.ty),
                                            program.types().get(right.ty),
                                        ),
                                    ));
                                }
                                let left =
                                    use_value(&mut builder, &value_variables, left.id, function)
                                        .map_err(|message| {
                                            fail(Some(instruction.source), &message)
                                        })?;
                                let right = use_value(
                                    &mut builder,
                                    &value_variables,
                                    right.id,
                                    function,
                                )
                                .map_err(|message| fail(Some(instruction.source), &message))?;
                                match operator.as_str() {
                                    "+" if result_is_int => builder.ins().iadd(left, right),
                                    "-" if result_is_int => builder.ins().isub(left, right),
                                    "*" if result_is_int => builder.ins().imul(left, right),
                                    "/" | "%" if result_is_int => {
                                        let helper = module.declare_func_in_func(
                                            integer_division_id,
                                            builder.func,
                                        );
                                        let remainder = builder
                                            .ins()
                                            .iconst(types::I32, i64::from(operator == "%"));
                                        let call = builder.ins().call(
                                            helper,
                                            &[native_context, left, right, remainder],
                                        );
                                        guard_native_status(
                                            &mut builder,
                                            native_context,
                                            error_block,
                                        );
                                        *builder.inst_results(call).first().ok_or_else(|| {
                                            fail(
                                                Some(instruction.source),
                                                "native integer division helper returned no value",
                                            )
                                        })?
                                    }
                                    "==" if result_is_bool => {
                                        let comparison =
                                            builder.ins().icmp(IntCC::Equal, left, right);
                                        builder.ins().uextend(types::I64, comparison)
                                    }
                                    "!=" if result_is_bool => {
                                        let comparison =
                                            builder.ins().icmp(IntCC::NotEqual, left, right);
                                        builder.ins().uextend(types::I64, comparison)
                                    }
                                    "<" if result_is_bool => {
                                        let comparison =
                                            builder.ins().icmp(IntCC::SignedLessThan, left, right);
                                        builder.ins().uextend(types::I64, comparison)
                                    }
                                    ">" if result_is_bool => {
                                        let comparison = builder.ins().icmp(
                                            IntCC::SignedGreaterThan,
                                            left,
                                            right,
                                        );
                                        builder.ins().uextend(types::I64, comparison)
                                    }
                                    "<=" if result_is_bool => {
                                        let comparison = builder.ins().icmp(
                                            IntCC::SignedLessThanOrEqual,
                                            left,
                                            right,
                                        );
                                        builder.ins().uextend(types::I64, comparison)
                                    }
                                    ">=" if result_is_bool => {
                                        let comparison = builder.ins().icmp(
                                            IntCC::SignedGreaterThanOrEqual,
                                            left,
                                            right,
                                        );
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
                        }
                    }
                }
                CfgInstructionKind::ResumeValue => {
                    let expected_tag = if is_builtin(program, Some(result.ty), BuiltinType::Void) {
                        VJ_VALUE_NULL
                    } else {
                        native_value_tag(program, result.ty).ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native resumed task result must be Void, Int, Bool, String, or a supported nominal struct",
                            )
                        })?
                    };
                    if !matches!(
                        expected_tag,
                        VJ_VALUE_INT
                            | VJ_VALUE_BOOL
                            | VJ_VALUE_FLOAT64
                            | VJ_VALUE_NULL
                            | VJ_VALUE_HEAP_HANDLE
                    ) {
                        return Err(fail(
                            Some(instruction.source),
                            "native resumed task result has no supported value representation",
                        ));
                    }
                    let helper = module.declare_func_in_func(resume_value_id, builder.func);
                    let expected_tag = builder.ins().iconst(types::I32, i64::from(expected_tag));
                    let expected_type = builder
                        .ins()
                        .iconst(types::I32, i64::from(result.ty.index()));
                    let call = builder
                        .ins()
                        .call(helper, &[native_context, expected_tag, expected_type]);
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
                    if shared_cell_slots.contains(&slot.0) {
                        let initialized = builder.use_var(shared_cell_initialized[&slot.0]);
                        let has_cell = builder.ins().icmp_imm_s(IntCC::NotEqual, initialized, 0);
                        let cell_block = builder.create_block();
                        let local_block = builder.create_block();
                        let merge_block = builder.create_block();
                        builder.append_block_param(merge_block, types::I64);
                        builder
                            .ins()
                            .brif(has_cell, cell_block, &[], local_block, &[]);
                        builder.switch_to_block(cell_block);
                        let cell = builder.use_var(shared_cell_handles[&slot.0]);
                        let type_index = builder
                            .ins()
                            .iconst(types::I32, i64::from(result.ty.index()));
                        let helper = module.declare_func_in_func(cell_load_id, builder.func);
                        let call = builder
                            .ins()
                            .call(helper, &[native_context, cell, type_index]);
                        guard_native_status(&mut builder, native_context, error_block);
                        let Some(cell_value) = builder.inst_results(call).first().copied() else {
                            return Err(fail(
                                Some(instruction.source),
                                "native shared-cell load helper returned no value",
                            ));
                        };
                        builder
                            .ins()
                            .jump(merge_block, &[BlockArg::Value(cell_value)]);
                        builder.switch_to_block(local_block);
                        let local_value = builder.use_var(variable);
                        builder
                            .ins()
                            .jump(merge_block, &[BlockArg::Value(local_value)]);
                        builder.switch_to_block(merge_block);
                        builder.block_params(merge_block)[0]
                    } else {
                        builder.use_var(variable)
                    }
                }
                CfgInstructionKind::Phi(_) => {
                    unreachable!("phi nodes are assigned on their incoming edges")
                }
                CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                    ModuleBinding::Declaration(declaration),
                )) => {
                    if find_declaration(program, *declaration).is_some() {
                        let module_index =
                            u32::try_from(declaration.module.index()).map_err(|_| {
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
                        let packed = crate::native_abi::VjValue::function_id(
                            module_index,
                            declaration_index,
                        );
                        builder.ins().iconst(types::I64, packed.payload as i64)
                    } else if let Some(constant) = program
                        .modules
                        .iter()
                        .flat_map(|module| &module.constants)
                        .find(|constant| constant.declaration == *declaration)
                    {
                        if constant.ty != result.ty {
                            return Err(fail(
                                Some(instruction.source),
                                "module constant load has a mismatched checked type",
                            ));
                        }
                        match &constant.value {
                            ConstantValue::Bool(value) if result_is_bool => {
                                builder.ins().iconst(types::I64, i64::from(*value))
                            }
                            ConstantValue::Int(value) if result_is_int => {
                                builder.ins().iconst(types::I64, *value)
                            }
                            ConstantValue::Float(bits) if result_is_float => {
                                builder.ins().iconst(types::I64, *bits as i64)
                            }
                            ConstantValue::String(text) if result_is_string => {
                                if text.len() > MAX_NATIVE_STRING_BYTES {
                                    return Err(fail(
                                        Some(instruction.source),
                                        "native module string constant exceeds the supported size",
                                    ));
                                }
                                let byte_size = u32::try_from(text.len().max(1)).map_err(|_| {
                                    fail(
                                        Some(instruction.source),
                                        "native module string constant is too large",
                                    )
                                })?;
                                let literal_slot = builder.create_sized_stack_slot(
                                    StackSlotData::new(StackSlotKind::ExplicitSlot, byte_size, 0),
                                );
                                for (index, byte) in text.bytes().enumerate() {
                                    let offset = i32::try_from(index).map_err(|_| {
                                        fail(
                                            Some(instruction.source),
                                            "native module string constant offset exceeds Cranelift range",
                                        )
                                    })?;
                                    let byte_pointer = builder.ins().stack_addr(
                                        pointer_type,
                                        literal_slot,
                                        offset,
                                    );
                                    let byte_value =
                                        builder.ins().iconst(types::I8, i64::from(byte));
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
                                        "native module string constant length exceeds ABI range",
                                    )
                                })?;
                                let byte_count = builder.ins().iconst(types::I64, byte_count);
                                let literal_ref =
                                    module.declare_func_in_func(string_literal_id, builder.func);
                                let call = builder.ins().call(
                                    literal_ref,
                                    &[native_context, literal_pointer, byte_count],
                                );
                                guard_native_status(&mut builder, native_context, error_block);
                                *builder.inst_results(call).first().ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "module string constant helper returned no handle",
                                    )
                                })?
                            }
                            _ => {
                                return Err(fail(
                                    Some(instruction.source),
                                    "module constant value does not match its checked scalar type",
                                ));
                            }
                        }
                    } else {
                        let global = program
                            .modules
                            .iter()
                            .flat_map(|module| &module.globals)
                            .find(|global| global.declaration == *declaration);
                        let Some(global) = global else {
                            return Err(fail(
                                Some(instruction.source),
                                "native baseline cannot resolve this module declaration",
                            ));
                        };
                        if global.ty != result.ty {
                            return Err(fail(
                                Some(instruction.source),
                                "module global load has a mismatched checked type",
                            ));
                        }
                        if !native_global_storage_type_supported(program, global.ty) {
                            return Err(fail(
                                Some(instruction.source),
                                "native module global has no supported checked ABI representation",
                            ));
                        }
                        let module_index =
                            u32::try_from(declaration.module.index()).map_err(|_| {
                                fail(
                                    Some(instruction.source),
                                    "global module index exceeds ABI range",
                                )
                            })?;
                        let item_index = u32::try_from(declaration.item_index).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "global item index exceeds ABI range",
                            )
                        })?;
                        let module_index =
                            builder.ins().iconst(types::I32, i64::from(module_index));
                        let item_index = builder.ins().iconst(types::I32, i64::from(item_index));
                        let type_index = builder
                            .ins()
                            .iconst(types::I32, i64::from(global.ty.index()));
                        let helper = module.declare_func_in_func(global_load_id, builder.func);
                        let call = builder.ins().call(
                            helper,
                            &[native_context, module_index, item_index, type_index],
                        );
                        guard_native_status(&mut builder, native_context, error_block);
                        *builder.inst_results(call).first().ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native global load helper returned no value",
                            )
                        })?
                    }
                }
                CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                    ModuleBinding::EnumVariant {
                        declaration,
                        variant_index,
                    },
                )) => {
                    if program
                        .enum_variant_payload_count(*declaration, *variant_index)
                        .is_some_and(|count| count > 0)
                    {
                        if !matches!(
                            program.types().get(result.ty),
                            Ok(TypeKind::Function { .. })
                        ) {
                            return Err(fail(
                                Some(instruction.source),
                                "payload enum constructor has an invalid checked function type",
                            ));
                        }
                        // The constructor identity is consumed by its checked
                        // call below; it is never materialized as a runtime
                        // function value.
                        builder.ins().iconst(types::I64, 0)
                    } else {
                        if is_native_payload_enum(program, result.ty)
                            && matches!(
                                program.types().get(result.ty),
                                Ok(TypeKind::Nominal { declaration: actual, .. })
                                    if actual == declaration
                            )
                            && program.enum_variant_payload_count(*declaration, *variant_index)
                                == Some(0)
                        {
                            lower_native_empty_payload_enum_variant(
                                program,
                                function,
                                instruction.source,
                                result.ty,
                                *declaration,
                                *variant_index,
                                native_context,
                                pointer_type,
                                module,
                                enum_construct_id,
                                error_block,
                                &mut builder,
                            )?
                        } else {
                            if !is_native_unit_enum(program, result.ty)
                                || !matches!(
                                    program.types().get(result.ty),
                                    Ok(TypeKind::Nominal { declaration: actual, .. })
                                        if actual == declaration
                                )
                                || program.enum_variant_payload_count(*declaration, *variant_index)
                                    != Some(0)
                            {
                                return Err(fail(
                                    Some(instruction.source),
                                    "native baseline supports only checked unit-enum variants",
                                ));
                            }
                            let discriminant = i64::try_from(*variant_index).map_err(|_| {
                                fail(
                                    Some(instruction.source),
                                    "native unit-enum discriminant exceeds ABI range",
                                )
                            })?;
                            builder.ins().iconst(types::I64, discriminant)
                        }
                    }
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
                CfgInstructionKind::ArrayAppend { slot, value } => {
                    #[cfg(not(feature = "solution-native-baseline"))]
                    return Err(fail(
                        Some(instruction.source),
                        "this native backend does not support mutable array append",
                    ));
                    #[cfg(feature = "solution-native-baseline")]
                    {
                        let array_type = function
                            .locals
                            .iter()
                            .find(|local| local.slot == *slot)
                            .map(|local| local.ty)
                            .ok_or_else(|| {
                                fail(
                                    Some(instruction.source),
                                    "native array append local has no checked type",
                                )
                            })?;
                        if !is_native_int_array(program, array_type)
                            && !is_native_string_array(program, array_type)
                            && !is_native_struct_array(program, array_type)
                            && !is_native_generic_array(program, array_type)
                        {
                            return Err(fail(
                                Some(instruction.source),
                                "native append currently supports bounded [Int], [String], and nominal arrays",
                            ));
                        }
                        let value_tag = native_value_tag(program, value.ty)
                            .filter(|tag| {
                                matches!(
                                    *tag,
                                    VJ_VALUE_INT
                                        | VJ_VALUE_BOOL
                                        | VJ_VALUE_FLOAT64
                                        | VJ_VALUE_HEAP_HANDLE
                                )
                            })
                            .ok_or_else(|| {
                                fail(
                                    Some(instruction.source),
                                    "native array append value has no supported ABI tag",
                                )
                            })?;
                        let array_variable =
                            local_variables.get(slot.0).copied().ok_or_else(|| {
                                fail(
                                    Some(instruction.source),
                                    "native array append local slot is invalid",
                                )
                            })?;
                        let array_payload = builder.use_var(array_variable);
                        let value_payload =
                            use_value(&mut builder, &value_variables, value.id, function)
                                .map_err(|message| fail(Some(instruction.source), &message))?;
                        let helper = module.declare_func_in_func(array_append_id, builder.func);
                        let array_type_index = builder
                            .ins()
                            .iconst(types::I32, i64::from(array_type.index()));
                        let value_tag_value =
                            builder.ins().iconst(types::I32, i64::from(value_tag));
                        let call = builder.ins().call(
                            helper,
                            &[
                                native_context,
                                array_payload,
                                array_type_index,
                                value_tag_value,
                                value_payload,
                            ],
                        );
                        guard_native_status(&mut builder, native_context, error_block);
                        let updated_array =
                            builder.inst_results(call).first().copied().ok_or_else(|| {
                                fail(
                                    Some(instruction.source),
                                    "native array append helper returned no updated array",
                                )
                            })?;
                        builder.def_var(array_variable, updated_array);
                        builder.ins().iconst(types::I64, 0)
                    }
                }
                CfgInstructionKind::ArraySet { slot, index, value } => {
                    #[cfg(not(feature = "solution-native-baseline"))]
                    return Err(fail(
                        Some(instruction.source),
                        "this native backend does not support mutable array assignment",
                    ));
                    #[cfg(feature = "solution-native-baseline")]
                    {
                        let array_type = function
                            .locals
                            .iter()
                            .find(|local| local.slot == *slot)
                            .map(|local| local.ty)
                            .ok_or_else(|| {
                                fail(
                                    Some(instruction.source),
                                    "native array assignment local has no checked type",
                                )
                            })?;
                        if !is_native_int_array(program, array_type)
                            && !is_native_string_array(program, array_type)
                            && !is_native_function_array(program, array_type)
                            && !is_native_struct_array(program, array_type)
                            && !is_native_generic_array(program, array_type)
                        {
                            return Err(fail(
                                Some(instruction.source),
                                "native array assignment requires a supported checked array type",
                            ));
                        }
                        if !is_builtin(program, Some(index.ty), BuiltinType::Int) {
                            return Err(fail(
                                Some(instruction.source),
                                "native array assignment index must be Int",
                            ));
                        }
                        let value_tag = native_value_tag(program, value.ty)
                            .filter(|tag| {
                                matches!(
                                    *tag,
                                    VJ_VALUE_INT
                                        | VJ_VALUE_BOOL
                                        | VJ_VALUE_FLOAT64
                                        | VJ_VALUE_FUNCTION_ID
                                        | VJ_VALUE_HEAP_HANDLE
                                )
                            })
                            .ok_or_else(|| {
                                fail(
                                    Some(instruction.source),
                                    "native array assignment value has no supported ABI tag",
                                )
                            })?;
                        let array_variable =
                            local_variables.get(slot.0).copied().ok_or_else(|| {
                                fail(
                                    Some(instruction.source),
                                    "native array assignment local slot is invalid",
                                )
                            })?;
                        let array_payload = builder.use_var(array_variable);
                        let index_payload =
                            use_value(&mut builder, &value_variables, index.id, function)
                                .map_err(|message| fail(Some(instruction.source), &message))?;
                        let value_payload =
                            use_value(&mut builder, &value_variables, value.id, function)
                                .map_err(|message| fail(Some(instruction.source), &message))?;
                        let helper = module.declare_func_in_func(array_set_id, builder.func);
                        let array_type_index = builder
                            .ins()
                            .iconst(types::I32, i64::from(array_type.index()));
                        let value_tag_value =
                            builder.ins().iconst(types::I32, i64::from(value_tag));
                        let call = builder.ins().call(
                            helper,
                            &[
                                native_context,
                                array_payload,
                                index_payload,
                                array_type_index,
                                value_tag_value,
                                value_payload,
                            ],
                        );
                        guard_native_status(&mut builder, native_context, error_block);
                        let updated_array =
                            builder.inst_results(call).first().copied().ok_or_else(|| {
                                fail(
                                    Some(instruction.source),
                                    "native array assignment helper returned no updated array",
                                )
                            })?;
                        builder.def_var(array_variable, updated_array);
                        value_payload
                    }
                }
                CfgInstructionKind::ArrayReplace {
                    receiver,
                    index,
                    value,
                } => {
                    #[cfg(not(feature = "solution-native-baseline"))]
                    return Err(fail(
                        Some(instruction.source),
                        "this native backend does not support array element replacement",
                    ));
                    #[cfg(feature = "solution-native-baseline")]
                    {
                        let array_type = receiver.ty;
                        if result.ty != array_type
                            || (!is_native_int_array(program, array_type)
                                && !is_native_string_array(program, array_type)
                                && !is_native_function_array(program, array_type)
                                && !is_native_struct_array(program, array_type)
                                && !is_native_generic_array(program, array_type))
                        {
                            return Err(fail(
                                Some(instruction.source),
                                "native array replacement requires a supported checked array type",
                            ));
                        }
                        if !is_builtin(program, Some(index.ty), BuiltinType::Int) {
                            return Err(fail(
                                Some(instruction.source),
                                "native array replacement index must be Int",
                            ));
                        }
                        let value_tag = native_value_tag(program, value.ty)
                            .filter(|tag| {
                                matches!(
                                    *tag,
                                    VJ_VALUE_INT
                                        | VJ_VALUE_BOOL
                                        | VJ_VALUE_FLOAT64
                                        | VJ_VALUE_FUNCTION_ID
                                        | VJ_VALUE_HEAP_HANDLE
                                )
                            })
                            .ok_or_else(|| {
                                fail(
                                    Some(instruction.source),
                                    "native array replacement value has no supported ABI tag",
                                )
                            })?;
                        let array_payload =
                            use_value(&mut builder, &value_variables, receiver.id, function)
                                .map_err(|message| fail(Some(instruction.source), &message))?;
                        let index_payload =
                            use_value(&mut builder, &value_variables, index.id, function)
                                .map_err(|message| fail(Some(instruction.source), &message))?;
                        let value_payload =
                            use_value(&mut builder, &value_variables, value.id, function)
                                .map_err(|message| fail(Some(instruction.source), &message))?;
                        let helper = module.declare_func_in_func(array_set_id, builder.func);
                        let array_type_index = builder
                            .ins()
                            .iconst(types::I32, i64::from(array_type.index()));
                        let value_tag_value =
                            builder.ins().iconst(types::I32, i64::from(value_tag));
                        let call = builder.ins().call(
                            helper,
                            &[
                                native_context,
                                array_payload,
                                index_payload,
                                array_type_index,
                                value_tag_value,
                                value_payload,
                            ],
                        );
                        guard_native_status(&mut builder, native_context, error_block);
                        *builder.inst_results(call).first().ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native array replacement helper returned no value",
                            )
                        })?
                    }
                }
                CfgInstructionKind::CallableNarrow(value) => {
                    if !is_function_type(program, result.ty)
                        || !is_builtin(program, Some(value.ty), BuiltinType::Any)
                    {
                        return Err(fail(
                            Some(instruction.source),
                            "native callable narrowing has an invalid checked type pair",
                        ));
                    }
                    use_value(&mut builder, &value_variables, value.id, function)
                        .map_err(|message| fail(Some(instruction.source), &message))?
                }
                CfgInstructionKind::Call { callee, arguments } => {
                    if native_value_tag(program, result.ty).is_none()
                        && !is_builtin(program, Some(result.ty), BuiltinType::Void)
                        && native_value_tag_with_targets(
                            program,
                            function,
                            &result,
                            function_target_values,
                        )
                        .is_none()
                    {
                        return Err(fail(
                            Some(instruction.source),
                            "native call result has no supported ABI value tag",
                        ));
                    }
                    if let Some((declaration, variant)) =
                        enum_constructor_values.get(&callee.id).copied()
                    {
                        lower_native_enum_constructor(
                            program,
                            function,
                            instruction.source,
                            callee.ty,
                            result.ty,
                            declaration,
                            variant,
                            arguments,
                            native_context,
                            pointer_type,
                            module,
                            enum_construct_id,
                            error_block,
                            &mut builder,
                            &value_variables,
                        )?
                    } else if let Some(declaration) =
                        direct_function_values.get(&callee.id).copied()
                    {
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
                        if target.asynchronous
                            || native_activation_declarations.contains(&declaration)
                        {
                            if target.asynchronous && !result_is_task {
                                return Err(fail(
                                    Some(instruction.source),
                                    "native async calls must produce a Task handle",
                                ));
                            }
                            let mut native_arguments =
                                Vec::with_capacity(arguments.len() + target.captures.len());
                            let mut native_argument_types =
                                Vec::with_capacity(arguments.len() + target.captures.len());
                            let mut native_argument_tags =
                                Vec::with_capacity(arguments.len() + target.captures.len());
                            let mut native_shared_cell_arguments = vec![false; arguments.len()];
                            let mut captured_root_count = 0;
                            for (argument_index, (argument, parameter)) in
                                arguments.iter().zip(&target.parameters).enumerate()
                            {
                                let argument_tag = if is_function_type(program, parameter.ty) {
                                    native_value_tag_with_targets(
                                        program,
                                        function,
                                        &argument.value,
                                        function_target_values,
                                    )
                                } else {
                                    native_value_tag(program, parameter.ty)
                                };
                                let compatible = argument.value.ty == parameter.ty
                                    && argument_tag.is_some_and(|tag| {
                                        matches!(
                                            tag,
                                            VJ_VALUE_INT
                                                | VJ_VALUE_BOOL
                                                | VJ_VALUE_FLOAT64
                                                | VJ_VALUE_HEAP_HANDLE
                                                | VJ_VALUE_TASK_HANDLE
                                                | VJ_VALUE_FUNCTION_ID
                                        ) && native_value_tag_matches_type(
                                            program,
                                            parameter.ty,
                                            tag,
                                        )
                                    });
                                if !compatible {
                                    return Err(fail(
                                        Some(instruction.source),
                                        &format!(
                                            "native async call argument {argument_index} is not ABI-compatible (argument type {:?}, parameter type {:?}, representation {argument_tag:?}, proven callable targets {:?})",
                                            program.types().get(argument.value.ty),
                                            program.types().get(parameter.ty),
                                            function_target_values.get(&argument.value.id),
                                        ),
                                    ));
                                }
                                let argument_value =
                                    if let Some(owner_variable) = owner_parameter_by_value
                                        .get(&argument.value.id)
                                        .and_then(|slot| parameter_owner_variables.get(slot))
                                    {
                                        builder.use_var(*owner_variable)
                                    } else {
                                        use_value(
                                            &mut builder,
                                            &value_variables,
                                            argument.value.id,
                                            function,
                                        )
                                        .map_err(|message| fail(Some(instruction.source), &message))?
                                    };
                                native_arguments.push(argument_value);
                                native_argument_types.push(parameter.ty);
                                native_argument_tags.push(argument_tag.ok_or_else(|| {
                                    fail(
                                        Some(instruction.source),
                                        "native async argument lost its validated ABI tag",
                                    )
                                })?);
                            }
                            if !target.captures.is_empty() {
                                if !native_closure_signature_matches(program, callee.ty, target) {
                                    return Err(fail(
                                        Some(instruction.source),
                                        "captured native async target does not match its checked function type",
                                    ));
                                }
                                let closure_value =
                                    use_value(&mut builder, &value_variables, callee.id, function)
                                        .map_err(|message| {
                                            fail(Some(instruction.source), &message)
                                        })?;
                                let captures = lower_native_closure_captures(
                                    program,
                                    function,
                                    instruction.source,
                                    target,
                                    closure_value,
                                    native_context,
                                    pointer_type,
                                    module,
                                    closure_captures_id,
                                    error_block,
                                    &mut builder,
                                )?;
                                for (capture, (value, capture_tag, shared)) in
                                    target.captures.iter().zip(captures)
                                {
                                    append_native_safepoint_root(
                                        function,
                                        instruction.source,
                                        native_roots.as_ref(),
                                        safepoint_root_count + captured_root_count,
                                        capture_tag,
                                        value,
                                        &mut builder,
                                    )?;
                                    captured_root_count += 1;
                                    native_arguments.push(value);
                                    native_argument_types.push(capture.ty);
                                    native_argument_tags.push(capture_tag);
                                    native_shared_cell_arguments.push(shared);
                                }
                            }
                            lower_native_task_call(
                                program,
                                function,
                                instruction.source,
                                declaration,
                                &native_argument_types,
                                &native_arguments,
                                &native_argument_tags,
                                &native_shared_cell_arguments,
                                pointer_type,
                                module,
                                create_task_id,
                                native_context,
                                native_function_identity(function).is_some_and(|caller| {
                                    native_activation_declarations.contains(&caller)
                                }),
                                !target.asynchronous,
                                &mut builder,
                            )?
                        } else {
                            let Some(target_id) = function_ids.get(&declaration).copied() else {
                                return Err(fail(
                                    Some(instruction.source),
                                    "native direct-call target is outside the compiled function set",
                                ));
                            };
                            let returns_in_frame =
                                native_frame_return_declarations.contains(&declaration);
                            let mut native_arguments = vec![native_context];
                            let frame_result = if returns_in_frame {
                                let stack_slot = inline_scalar_record_slots
                                    .get(&result.id)
                                    .copied()
                                    .ok_or_else(|| {
                                        fail(
                                            Some(instruction.source),
                                            "typed direct-call result has no caller-owned frame",
                                        )
                                    })?;
                                let buffer = builder.ins().stack_addr(pointer_type, stack_slot, 0);
                                native_arguments.push(buffer);
                                Some(buffer)
                            } else {
                                None
                            };
                            for (parameter_index, (argument, parameter)) in
                                arguments.iter().zip(&target.parameters).enumerate()
                            {
                                let compatible =
                                    if is_builtin(program, Some(parameter.ty), BuiltinType::Any) {
                                        is_builtin(
                                            program,
                                            Some(argument.value.ty),
                                            BuiltinType::Any,
                                        ) && function_target_values
                                            .get(&argument.value.id)
                                            .is_some_and(|targets| !targets.is_empty())
                                    } else {
                                        argument.value.ty == parameter.ty
                                            && native_value_tag(program, parameter.ty).is_some()
                                    };
                                if !compatible {
                                    return Err(fail(
                                        Some(instruction.source),
                                        "native direct calls require matching supported parameter types",
                                    ));
                                }
                                let argument_value = if native_frame_parameters_by_declaration
                                    .get(&declaration)
                                    .is_some_and(|indices| indices.contains(&parameter_index))
                                {
                                    lower_native_record_frame_argument(
                                        program,
                                        function,
                                        instruction.source,
                                        &argument.value,
                                        inline_scalar_records,
                                        &value_variables,
                                        frame_layouts,
                                        pointer_type,
                                        module,
                                        struct_fields_id,
                                        native_context,
                                        error_block,
                                        &mut builder,
                                    )?
                                } else {
                                    use_value(
                                        &mut builder,
                                        &value_variables,
                                        argument.value.id,
                                        function,
                                    )
                                    .map_err(|message| fail(Some(instruction.source), &message))?
                                };
                                native_arguments.push(argument_value);
                            }
                            let mut captured_root_count = 0;
                            if !target.captures.is_empty() {
                                if !native_closure_signature_matches(program, callee.ty, target) {
                                    return Err(fail(
                                        Some(instruction.source),
                                        "captured native call target does not match its checked function type",
                                    ));
                                }
                                let closure_value =
                                    use_value(&mut builder, &value_variables, callee.id, function)
                                        .map_err(|message| {
                                            fail(Some(instruction.source), &message)
                                        })?;
                                let captures = lower_native_closure_captures(
                                    program,
                                    function,
                                    instruction.source,
                                    target,
                                    closure_value,
                                    native_context,
                                    pointer_type,
                                    module,
                                    closure_captures_id,
                                    error_block,
                                    &mut builder,
                                )?;
                                for (capture_value, capture_tag, _shared) in captures {
                                    append_native_safepoint_root(
                                        function,
                                        instruction.source,
                                        native_roots.as_ref(),
                                        safepoint_root_count + captured_root_count,
                                        capture_tag,
                                        capture_value,
                                        &mut builder,
                                    )?;
                                    captured_root_count += 1;
                                    native_arguments.push(capture_value);
                                }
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
                            if let Some(frame_result) = frame_result {
                                if pointer_type == types::I64 {
                                    frame_result
                                } else {
                                    builder.ins().uextend(types::I64, frame_result)
                                }
                            } else {
                                let Some(value) = builder.inst_results(call).first().copied()
                                else {
                                    return Err(fail(
                                        Some(instruction.source),
                                        "native direct call did not produce a result",
                                    ));
                                };
                                value
                            }
                        }
                    } else if let Some(targets) = function_target_values.get(&callee.id) {
                        if targets.is_empty() {
                            let status_offset =
                                i32::try_from(std::mem::offset_of!(NativeRuntimeContext, status))
                                    .map_err(|_| {
                                    fail(
                                        Some(instruction.source),
                                        "native runtime status offset exceeds ABI range",
                                    )
                                })?;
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
                            let unreachable = builder.create_block();
                            builder.switch_to_block(unreachable);
                            builder.ins().iconst(types::I64, 0)
                        } else {
                            if targets.len() < 2 {
                                return Err(fail(
                                    Some(instruction.source),
                                    "native callable target analysis produced an empty target set",
                                ));
                            }
                            let owner_arguments = arguments
                                .iter()
                                .map(|argument| {
                                    owner_parameter_by_value
                                        .get(&argument.value.id)
                                        .and_then(|slot| parameter_owner_variables.get(slot))
                                        .copied()
                                        .map(|variable| builder.use_var(variable))
                                })
                                .collect::<Vec<_>>();
                            lower_native_dynamic_function_call(
                                program,
                                function,
                                instruction.source,
                                callee,
                                targets,
                                arguments,
                                result,
                                &value_variables,
                                &owner_arguments,
                                &function_ids,
                                pointer_type,
                                module,
                                native_context,
                                closure_captures_id,
                                closure_target_id,
                                frame_enter_id,
                                frame_leave_id,
                                create_task_id,
                                error_block,
                                function_target_values,
                                native_activation_declarations,
                                native_roots.as_ref(),
                                safepoint_root_count,
                                &mut builder,
                            )?
                        }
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
                            function_target_values,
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
            if async_call_continuation {
                let continuation_index = call_continuations
                    .iter()
                    .position(|continuation| {
                        continuation.block == cfg_block.id
                            && continuation.instruction_index == instruction_index
                    })
                    .ok_or_else(|| {
                        fail(
                            Some(instruction.source),
                            "native async call has no continuation liveness facts",
                        )
                    })?;
                let continuation = &call_continuations[continuation_index];
                let state = native_call_resume_state(
                    function.module,
                    function.blocks.len(),
                    continuation_index,
                )
                .map_err(|error| fail(Some(instruction.source), &error.message))?;
                let status_offset =
                    i32::try_from(std::mem::offset_of!(NativeRuntimeContext, status)).map_err(
                        |_| {
                            fail(
                                Some(instruction.source),
                                "native context status offset exceeds Cranelift range",
                            )
                        },
                    )?;
                let status = builder.ins().load(
                    types::I32,
                    MemFlagsData::trusted(),
                    native_context,
                    status_offset,
                );
                let activation_requested = builder.ins().icmp_imm_s(
                    IntCC::Equal,
                    status,
                    i64::from(NATIVE_ACTIVATION_STATUS),
                );
                let activation_block = builder.create_block();
                builder.ins().brif(
                    activation_requested,
                    activation_block,
                    &[],
                    error_block,
                    &[],
                );
                builder.switch_to_block(activation_block);
                for local in &continuation.live_slots {
                    let slot = local.slot;
                    if rematerialized_parameters.contains(&slot) {
                        continue;
                    }
                    if let Some(record_spill) = continuation_layout.inline_locals.get(&slot) {
                        let root = inline_record_selection
                            .locals
                            .get(&slot)
                            .copied()
                            .ok_or_else(|| {
                                fail(Some(instruction.source), "inline local has no SSA owner")
                            })?;
                        let stack_slot = inline_scalar_record_slots
                            .get(&root)
                            .copied()
                            .ok_or_else(|| {
                                fail(Some(instruction.source), "inline local has no stack slot")
                            })?;
                        let record = frame_layouts.record(local.ty).ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "inline local has no checked layout",
                            )
                        })?;
                        spill_native_inline_record(
                            program,
                            &frame_layouts,
                            function,
                            record,
                            record_spill,
                            stack_slot,
                            native_context,
                            pointer_type,
                            &mut builder,
                        )?;
                        continue;
                    }
                    let spill = continuation_layout.locals.get(&slot).ok_or_else(|| {
                        fail(Some(instruction.source), "live local has no spill slot")
                    })?;
                    let variable = local_variables.get(slot.0).copied().ok_or_else(|| {
                        fail(
                            Some(instruction.source),
                            "live local slot is outside the function",
                        )
                    })?;
                    let mut payload = builder.use_var(variable);
                    if let Some(cell_spill) = continuation_layout.shared_cells.get(&slot) {
                        let initialized = builder.use_var(shared_cell_initialized[&slot.0]);
                        let cell = builder.use_var(shared_cell_handles[&slot.0]);
                        let zero = builder.ins().iconst(types::I64, 0);
                        let initialized_value = builder.ins().iconst(types::I8, 1);
                        let uninitialized_value = builder.ins().iconst(types::I8, 0);
                        let is_initialized =
                            builder.ins().icmp_imm_s(IntCC::NotEqual, initialized, 0);
                        let raw_value = builder.ins().select(is_initialized, zero, payload);
                        let cell_payload = builder.ins().select(is_initialized, cell, zero);
                        let slot_initialized = builder.ins().select(
                            is_initialized,
                            initialized_value,
                            uninitialized_value,
                        );
                        payload = raw_value;
                        native_frame_spill_store(
                            native_context,
                            pointer_type,
                            cell_spill.index,
                            cell_payload,
                            slot_initialized,
                            function,
                            &mut builder,
                        )?;
                    }
                    let initialized = builder.ins().iconst(types::I8, 1);
                    native_frame_spill_store(
                        native_context,
                        pointer_type,
                        spill.index,
                        payload,
                        initialized,
                        function,
                        &mut builder,
                    )?;
                }
                for live in &continuation.live_values {
                    if enum_constructor_values.contains_key(&live.id) {
                        continue;
                    }
                    if let Some(record_spill) = continuation_layout.inline_records.get(&live.id) {
                        let record = frame_layouts.record(live.ty).ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "inline value has no checked layout",
                            )
                        })?;
                        let root = inline_record_selection
                            .origins
                            .get(&live.id)
                            .copied()
                            .ok_or_else(|| {
                                fail(Some(instruction.source), "inline value has no stack owner")
                            })?;
                        let stack_slot = inline_scalar_record_slots
                            .get(&root)
                            .copied()
                            .ok_or_else(|| {
                                fail(Some(instruction.source), "inline value has no stack slot")
                            })?;
                        spill_native_inline_record(
                            program,
                            &frame_layouts,
                            function,
                            record,
                            record_spill,
                            stack_slot,
                            native_context,
                            pointer_type,
                            &mut builder,
                        )?;
                        continue;
                    }
                    let spill = continuation_layout.values.get(&live.id).ok_or_else(|| {
                        fail(Some(instruction.source), "live value has no spill slot")
                    })?;
                    let payload = use_value(&mut builder, &value_variables, live.id, function)
                        .map_err(|message| fail(Some(instruction.source), &message))?;
                    let initialized = builder.ins().iconst(types::I8, 1);
                    native_frame_spill_store(
                        native_context,
                        pointer_type,
                        spill.index,
                        payload,
                        initialized,
                        function,
                        &mut builder,
                    )?;
                }
                let frame_offset = i32::try_from(std::mem::offset_of!(NativeRuntimeContext, frame))
                    .map_err(|_| {
                        fail(
                            Some(instruction.source),
                            "native context frame offset exceeds Cranelift range",
                        )
                    })?;
                let frame_pointer = builder.ins().load(
                    pointer_type,
                    MemFlagsData::trusted(),
                    native_context,
                    frame_offset,
                );
                let state_offset = i32::try_from(std::mem::offset_of!(VjNativeFrame, resume_state))
                    .map_err(|_| {
                        fail(
                            Some(instruction.source),
                            "native frame state offset exceeds Cranelift range",
                        )
                    })?;
                let state_value = builder.ins().iconst(types::I32, i64::from(state));
                builder.ins().store(
                    MemFlagsData::trusted(),
                    state_value,
                    frame_pointer,
                    state_offset,
                );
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
                let resume_block = call_resume_blocks
                    .get(&(cfg_block.id, instruction_index))
                    .copied()
                    .ok_or_else(|| {
                        fail(
                            Some(instruction.source),
                            "native async call has no generated resume block",
                        )
                    })?;
                builder.switch_to_block(resume_block);
            }
        }

        match &cfg_block.terminator {
            CfgTerminator::Jump(target) => {
                let target = native_phi_edge_target(
                    function,
                    cfg_block.id,
                    *target,
                    &blocks,
                    &mut builder,
                    &mut phi_edges,
                )
                .map_err(|message| fail(None, message))?;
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
                let if_true = native_phi_edge_target(
                    function,
                    cfg_block.id,
                    *if_true,
                    &blocks,
                    &mut builder,
                    &mut phi_edges,
                )
                .map_err(|message| fail(None, message))?;
                let if_false = native_phi_edge_target(
                    function,
                    cfg_block.id,
                    *if_false,
                    &blocks,
                    &mut builder,
                    &mut phi_edges,
                )
                .map_err(|message| fail(None, message))?;
                builder.ins().brif(condition, if_true, &[], if_false, &[]);
            }
            CfgTerminator::EnumMatch {
                value,
                declaration,
                targets,
                wildcard,
            } => {
                let variant_count = native_enum_payload_counts(program, *declaration)
                    .map_or(0, |variants| variants.len());
                let enum_type_matches = matches!(
                    program.types().get(value.ty),
                    Ok(TypeKind::Nominal { declaration: actual, .. })
                        if actual == declaration
                );
                if (!is_native_unit_enum(program, value.ty)
                    && !is_native_payload_enum(program, value.ty))
                    || !enum_type_matches
                    || variant_count == 0
                    || targets.len() > variant_count
                    || targets.iter().enumerate().any(|(variant, _)| {
                        program
                            .enum_variant_payload_count(*declaration, variant)
                            .is_none()
                    })
                    || (wildcard.is_none()
                        && (targets.len() != variant_count || targets.iter().any(Option::is_none)))
                {
                    return Err(fail(
                        None,
                        "native baseline enum matching requires a complete checked enum schema",
                    ));
                }
                let value_type = value.ty;
                let value = use_value(&mut builder, &value_variables, value.id, function)
                    .map_err(|message| fail(None, &message))?;
                let enum_tag = if is_native_payload_enum(program, value_type) {
                    let root_point = terminator_safepoints
                        .iter()
                        .find(|point| {
                            point.block == cfg_block.id
                                && point.instruction_index == cfg_block.instructions.len()
                        })
                        .ok_or_else(|| {
                            fail(
                                None,
                                "native enum match is missing terminator liveness facts",
                            )
                        })?;
                    let root_layout = native_roots
                        .as_ref()
                        .ok_or_else(|| fail(None, "native enum match has no root layout"))?;
                    let root_source = cfg_block
                        .instructions
                        .last()
                        .map(|instruction| instruction.source)
                        .unwrap_or(crate::syntax::Span { start: 0, end: 0 });
                    let roots_published = store_native_safepoint_roots(
                        program,
                        function,
                        frame_layouts,
                        pointer_type,
                        root_source,
                        root_point,
                        function_target_values,
                        &host_function_values,
                        &value_variables,
                        &enum_constructor_values,
                        inline_scalar_records,
                        &inline_record_selection.locals,
                        &local_variables,
                        &shared_cell_slots,
                        &shared_cell_handles,
                        &shared_cell_initialized,
                        root_layout,
                        &mut builder,
                    )? > 0;
                    let module_index = u32::try_from(declaration.module.index())
                        .map_err(|_| fail(None, "native enum module exceeds ABI range"))?;
                    let item_index = u32::try_from(declaration.item_index)
                        .map_err(|_| fail(None, "native enum declaration exceeds ABI range"))?;
                    let helper = module.declare_func_in_func(enum_tag_id, builder.func);
                    let module_index = builder.ins().iconst(types::I32, i64::from(module_index));
                    let item_index = builder.ins().iconst(types::I32, i64::from(item_index));
                    let type_index = builder
                        .ins()
                        .iconst(types::I32, i64::from(value_type.index()));
                    let call = builder.ins().call(
                        helper,
                        &[native_context, value, module_index, item_index, type_index],
                    );
                    guard_native_status(&mut builder, native_context, error_block);
                    let enum_tag = *builder
                        .inst_results(call)
                        .first()
                        .ok_or_else(|| fail(None, "native enum-tag helper returned no value"))?;
                    if roots_published {
                        clear_native_safepoint_roots(function, root_layout, &mut builder)?;
                    }
                    enum_tag
                } else {
                    value
                };
                let fallback = match wildcard {
                    Some(target) => native_phi_edge_target(
                        function,
                        cfg_block.id,
                        *target,
                        &blocks,
                        &mut builder,
                        &mut phi_edges,
                    )
                    .map_err(|message| fail(None, message))?,
                    None => error_block,
                };
                let matched = targets
                    .iter()
                    .enumerate()
                    .filter_map(|(variant, target)| target.map(|target| (variant, target)));
                let matched = matched.collect::<Vec<_>>();
                for (position, (variant, target)) in matched.iter().enumerate() {
                    let target = native_phi_edge_target(
                        function,
                        cfg_block.id,
                        *target,
                        &blocks,
                        &mut builder,
                        &mut phi_edges,
                    )
                    .map_err(|message| fail(None, message))?;
                    let discriminant = i64::try_from(*variant)
                        .map_err(|_| fail(None, "enum discriminant exceeds ABI range"))?;
                    let condition = builder
                        .ins()
                        .icmp_imm_s(IntCC::Equal, enum_tag, discriminant);
                    let next = if position + 1 == matched.len() {
                        fallback
                    } else {
                        builder.create_block()
                    };
                    builder.ins().brif(condition, target, &[], next, &[]);
                    if position + 1 != matched.len() {
                        builder.switch_to_block(next);
                    }
                }
                if matched.is_empty() {
                    builder.ins().jump(fallback, &[]);
                }
            }
            CfgTerminator::ForEachArray {
                iterable,
                slot,
                body,
                exit,
            } => {
                let array_type = match program.types().get(iterable.ty) {
                    Ok(TypeKind::Array(element_type)) => *element_type,
                    _ => return Err(fail(None, "native array iteration requires an array")),
                };
                if !is_native_int_array(program, iterable.ty)
                    && !is_native_string_array(program, iterable.ty)
                    && !is_native_struct_array(program, iterable.ty)
                    && !is_native_generic_array(program, iterable.ty)
                {
                    return Err(fail(
                        None,
                        "native array iteration requires a supported checked array type",
                    ));
                }
                let local = local_variables
                    .get(slot.0)
                    .copied()
                    .ok_or_else(|| fail(None, "array iteration local slot is invalid"))?;
                let iteration = array_iteration_variables
                    .get(&cfg_block.id)
                    .copied()
                    .ok_or_else(|| fail(None, "array iteration counter is missing"))?;
                let index = builder.use_var(iteration);
                let array = use_value(&mut builder, &value_variables, iterable.id, function)
                    .map_err(|message| fail(None, &message))?;
                let root_point = terminator_safepoints
                    .iter()
                    .find(|point| {
                        point.block == cfg_block.id
                            && point.instruction_index == cfg_block.instructions.len()
                    })
                    .ok_or_else(|| {
                        fail(
                            None,
                            "native array iteration is missing terminator liveness facts",
                        )
                    })?;
                let root_layout = native_roots
                    .as_ref()
                    .ok_or_else(|| fail(None, "native array iteration has no root layout"))?;
                let root_source = cfg_block
                    .instructions
                    .last()
                    .map(|instruction| instruction.source)
                    .unwrap_or(crate::syntax::Span { start: 0, end: 0 });
                let roots_published = store_native_safepoint_roots(
                    program,
                    function,
                    frame_layouts,
                    pointer_type,
                    root_source,
                    root_point,
                    function_target_values,
                    &host_function_values,
                    &value_variables,
                    &enum_constructor_values,
                    inline_scalar_records,
                    &inline_record_selection.locals,
                    &local_variables,
                    &shared_cell_slots,
                    &shared_cell_handles,
                    &shared_cell_initialized,
                    root_layout,
                    &mut builder,
                )? > 0;
                let length_helper = module.declare_func_in_func(array_length_id, builder.func);
                let array_type_index = builder
                    .ins()
                    .iconst(types::I32, i64::from(iterable.ty.index()));
                let length_call = builder
                    .ins()
                    .call(length_helper, &[native_context, array, array_type_index]);
                guard_native_status(&mut builder, native_context, error_block);
                if roots_published {
                    clear_native_safepoint_roots(function, root_layout, &mut builder)?;
                }
                let length = *builder
                    .inst_results(length_call)
                    .first()
                    .ok_or_else(|| fail(None, "native array-length helper returned no value"))?;
                let has_next = builder.ins().icmp(IntCC::SignedLessThan, index, length);
                let body_target = native_phi_edge_target(
                    function,
                    cfg_block.id,
                    *body,
                    &blocks,
                    &mut builder,
                    &mut phi_edges,
                )
                .map_err(|message| fail(None, message))?;
                let exit = native_phi_edge_target(
                    function,
                    cfg_block.id,
                    *exit,
                    &blocks,
                    &mut builder,
                    &mut phi_edges,
                )
                .map_err(|message| fail(None, message))?;
                let next_block = builder.create_block();
                builder.ins().brif(has_next, next_block, &[], exit, &[]);
                builder.switch_to_block(next_block);

                let roots_published = store_native_safepoint_roots(
                    program,
                    function,
                    frame_layouts,
                    pointer_type,
                    root_source,
                    root_point,
                    function_target_values,
                    &host_function_values,
                    &value_variables,
                    &enum_constructor_values,
                    inline_scalar_records,
                    &inline_record_selection.locals,
                    &local_variables,
                    &shared_cell_slots,
                    &shared_cell_handles,
                    &shared_cell_initialized,
                    root_layout,
                    &mut builder,
                )? > 0;
                let element = if is_native_struct_array(program, iterable.ty) {
                    let helper = module.declare_func_in_func(struct_array_index_id, builder.func);
                    let array_type_index = builder
                        .ins()
                        .iconst(types::I32, i64::from(iterable.ty.index()));
                    let call = builder
                        .ins()
                        .call(helper, &[native_context, array, index, array_type_index]);
                    guard_native_status(&mut builder, native_context, error_block);
                    *builder
                        .inst_results(call)
                        .first()
                        .ok_or_else(|| fail(None, "native struct-array helper returned no value"))?
                } else if is_native_string_array(program, iterable.ty) {
                    let helper = module.declare_func_in_func(string_array_index_id, builder.func);
                    let array_type_index = builder
                        .ins()
                        .iconst(types::I32, i64::from(iterable.ty.index()));
                    let call = builder
                        .ins()
                        .call(helper, &[native_context, array, index, array_type_index]);
                    guard_native_status(&mut builder, native_context, error_block);
                    *builder
                        .inst_results(call)
                        .first()
                        .ok_or_else(|| fail(None, "native String-array helper returned no value"))?
                } else if is_native_generic_array(program, iterable.ty) {
                    let helper = module.declare_func_in_func(value_array_index_id, builder.func);
                    let array_type_index = builder
                        .ins()
                        .iconst(types::I32, i64::from(iterable.ty.index()));
                    let call = builder
                        .ins()
                        .call(helper, &[native_context, array, index, array_type_index]);
                    guard_native_status(&mut builder, native_context, error_block);
                    *builder
                        .inst_results(call)
                        .first()
                        .ok_or_else(|| fail(None, "native value-array helper returned no value"))?
                } else {
                    let helper = module.declare_func_in_func(int_array_index_id, builder.func);
                    let call = builder.ins().call(helper, &[native_context, array, index]);
                    guard_native_status(&mut builder, native_context, error_block);
                    *builder
                        .inst_results(call)
                        .first()
                        .ok_or_else(|| fail(None, "native Int-array helper returned no value"))?
                };
                if roots_published {
                    clear_native_safepoint_roots(function, root_layout, &mut builder)?;
                }
                if native_value_tag(program, array_type).is_none() {
                    return Err(fail(
                        None,
                        "native array iteration element has no supported native ABI value tag",
                    ));
                }
                builder.def_var(local, element);
                let next_index = builder.ins().iadd_imm_s(index, 1);
                builder.def_var(iteration, next_index);
                builder.ins().jump(body_target, &[]);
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
                    if rematerialized_parameters.contains(slot) {
                        continue;
                    }
                    if let Some(record_spill) = continuation_layout.inline_locals.get(slot) {
                        let root = inline_record_selection
                            .locals
                            .get(slot)
                            .copied()
                            .ok_or_else(|| fail(None, "inline record local has no SSA owner"))?;
                        let stack_slot = inline_scalar_record_slots
                            .get(&root)
                            .copied()
                            .ok_or_else(|| fail(None, "inline record local has no stack slot"))?;
                        let local_type = function
                            .locals
                            .iter()
                            .find(|local| local.slot == *slot)
                            .map(|local| local.ty)
                            .ok_or_else(|| fail(None, "inline record local has no checked type"))?;
                        let record = frame_layouts.record(local_type).ok_or_else(|| {
                            fail(None, "inline record local has no checked layout")
                        })?;
                        spill_native_inline_record(
                            program,
                            &frame_layouts,
                            function,
                            record,
                            record_spill,
                            stack_slot,
                            native_context,
                            pointer_type,
                            &mut builder,
                        )?;
                        continue;
                    }
                    let spill = continuation_layout
                        .locals
                        .get(slot)
                        .ok_or_else(|| fail(None, "live local has no native continuation slot"))?;
                    let variable = local_variables
                        .get(slot.0)
                        .copied()
                        .ok_or_else(|| fail(None, "live local slot is outside the function"))?;
                    let mut payload = builder.use_var(variable);
                    if let Some(cell_spill) = continuation_layout.shared_cells.get(slot) {
                        let initialized = builder.use_var(shared_cell_initialized[&slot.0]);
                        let cell = builder.use_var(shared_cell_handles[&slot.0]);
                        let zero = builder.ins().iconst(types::I64, 0);
                        let initialized_value = builder.ins().iconst(types::I8, 1);
                        let uninitialized_value = builder.ins().iconst(types::I8, 0);
                        let is_initialized =
                            builder.ins().icmp_imm_s(IntCC::NotEqual, initialized, 0);
                        let raw_value = builder.ins().select(is_initialized, zero, payload);
                        let cell_payload = builder.ins().select(is_initialized, cell, zero);
                        let slot_initialized = builder.ins().select(
                            is_initialized,
                            initialized_value,
                            uninitialized_value,
                        );
                        payload = raw_value;
                        native_frame_spill_store(
                            native_context,
                            pointer_type,
                            cell_spill.index,
                            cell_payload,
                            slot_initialized,
                            function,
                            &mut builder,
                        )?;
                    }
                    let initialized = builder.ins().iconst(types::I8, 1);
                    native_frame_spill_store(
                        native_context,
                        pointer_type,
                        spill.index,
                        payload,
                        initialized,
                        function,
                        &mut builder,
                    )?;
                }
                for value in &suspension.live_values {
                    if enum_constructor_values.contains_key(&value.id) {
                        continue;
                    }
                    if let Some(record_spill) = continuation_layout.inline_records.get(&value.id) {
                        let record = frame_layouts.record(value.ty).ok_or_else(|| {
                            fail(None, "suspended inline record has no checked frame layout")
                        })?;
                        let root = inline_record_selection
                            .origins
                            .get(&value.id)
                            .copied()
                            .ok_or_else(|| fail(None, "inline record value has no stack owner"))?;
                        let slot =
                            inline_scalar_record_slots
                                .get(&root)
                                .copied()
                                .ok_or_else(|| {
                                    fail(
                                        None,
                                        "suspended inline record has no invocation stack slot",
                                    )
                                })?;
                        spill_native_inline_record(
                            program,
                            &frame_layouts,
                            function,
                            record,
                            record_spill,
                            slot,
                            native_context,
                            pointer_type,
                            &mut builder,
                        )?;
                        continue;
                    }
                    let spill = continuation_layout.values.get(&value.id).ok_or_else(|| {
                        fail(None, "live CFG value has no native continuation slot")
                    })?;
                    let payload = use_value(&mut builder, &value_variables, value.id, function)
                        .map_err(|message| fail(None, &message))?;
                    let initialized = builder.ins().iconst(types::I8, 1);
                    native_frame_spill_store(
                        native_context,
                        pointer_type,
                        spill.index,
                        payload,
                        initialized,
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
            CfgTerminator::Return(Some(returned)) => {
                if native_value_tag_with_targets(
                    program,
                    function,
                    returned,
                    function_target_values,
                )
                .is_none()
                {
                    return Err(fail(
                        None,
                        "native baseline return type has no supported native ABI value tag",
                    ));
                }
                let value = use_value(&mut builder, &value_variables, returned.id, function)
                    .map_err(|message| fail(None, &message))?;
                if native_frame_return {
                    if !inline_scalar_records.contains(&returned.id) {
                        return Err(fail(None, "typed return is not an inline scalar record"));
                    }
                    let layout = frame_layouts.record(returned.ty).ok_or_else(|| {
                        fail(None, "typed return has no checked scalar frame layout")
                    })?;
                    if layout.word_kinds.is_empty()
                        || layout.word_kinds.iter().any(|kind| {
                            !matches!(
                                kind,
                                crate::native_frame_layout::NativeFrameWordKind::Scalar
                                    | crate::native_frame_layout::NativeFrameWordKind::Reference
                            )
                        })
                        || !frame_layouts.is_inline_word_record(returned.ty)
                    {
                        return Err(fail(
                            None,
                            "typed return contains an unsupported checked frame word",
                        ));
                    }
                    let source = if pointer_type == types::I64 {
                        value
                    } else {
                        builder.ins().ireduce(pointer_type, value)
                    };
                    let destination = native_frame_return_buffer.ok_or_else(|| {
                        fail(None, "typed return has no caller-owned frame buffer")
                    })?;
                    for word in 0..layout.word_kinds.len() {
                        let offset = word
                            .checked_mul(std::mem::size_of::<u64>())
                            .and_then(|bytes| i32::try_from(bytes).ok())
                            .ok_or_else(|| {
                                fail(None, "typed return word offset exceeds Cranelift range")
                            })?;
                        let source_word = builder.ins().iadd_imm_s(source, i64::from(offset));
                        let payload =
                            builder
                                .ins()
                                .load(types::I64, MemFlagsData::trusted(), source_word, 0);
                        let destination_word =
                            builder.ins().iadd_imm_s(destination, i64::from(offset));
                        builder
                            .ins()
                            .store(MemFlagsData::trusted(), payload, destination_word, 0);
                    }
                    let zero = builder.ins().iconst(types::I64, 0);
                    if let Some(root_layout) = &native_roots {
                        unlink_native_safepoint_roots(
                            function,
                            native_context,
                            root_layout,
                            &mut builder,
                        )?;
                    }
                    builder.ins().return_(&[zero]);
                } else {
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
            CfgTerminator::Failure(value) => {
                let _thrown = use_value(&mut builder, &value_variables, value.id, function)
                    .map_err(|message| fail(None, &message))?;
                let status_offset =
                    i32::try_from(std::mem::offset_of!(NativeRuntimeContext, status)).map_err(
                        |_| fail(None, "native context status offset exceeds Cranelift range"),
                    )?;
                let thrown_status = builder
                    .ins()
                    .iconst(types::I32, i64::from(NATIVE_LANGUAGE_THROW_STATUS));
                builder.ins().store(
                    MemFlagsData::trusted(),
                    thrown_status,
                    native_context,
                    status_offset,
                );
                builder.ins().jump(error_block, &[]);
            }
            CfgTerminator::Cancelled => {
                let status_offset =
                    i32::try_from(std::mem::offset_of!(NativeRuntimeContext, status)).map_err(
                        |_| fail(None, "native context status offset exceeds Cranelift range"),
                    )?;
                let cancelled_status = builder
                    .ins()
                    .iconst(types::I32, i64::from(NATIVE_CANCELLED_STATUS));
                builder.ins().store(
                    MemFlagsData::trusted(),
                    cancelled_status,
                    native_context,
                    status_offset,
                );
                builder.ins().jump(error_block, &[]);
            }
            CfgTerminator::Unreachable => {
                builder.ins().jump(error_block, &[]);
            }
            _ => {
                return Err(fail(
                    None,
                    "CFG terminator is not yet lowered by the native baseline prototype",
                ));
            }
        }
    }

    for (edge, predecessor, target) in phi_edges {
        let target_cfg = function
            .blocks
            .iter()
            .find(|block| block.id == target)
            .ok_or_else(|| fail(None, "phi edge target has no checked CFG block"))?;
        builder.switch_to_block(edge);
        for instruction in &target_cfg.instructions {
            let CfgInstructionKind::Phi(inputs) = &instruction.kind else {
                continue;
            };
            let Some(result) = instruction.result else {
                return Err(fail(None, "checked CFG phi node has no result"));
            };
            let input = inputs
                .iter()
                .find(|input| input.predecessor == predecessor)
                .ok_or_else(|| fail(None, "checked CFG phi node lacks its incoming edge"))?;
            if input.value.ty != result.ty {
                return Err(fail(
                    Some(instruction.source),
                    "checked CFG phi input type differs from its result type",
                ));
            }
            let value = if is_function_type(program, result.ty) {
                let declaration = direct_function_values
                    .get(&input.value.id)
                    .filter(|declaration| direct_function_values.get(&result.id) == Some(*declaration))
                    .ok_or_else(|| {
                        fail(
                            Some(instruction.source),
                            "native function phi requires the same statically resolved target on every incoming edge",
                        )
                    })?;
                let module_index = u32::try_from(declaration.module.index()).map_err(|_| {
                    fail(
                        Some(instruction.source),
                        "native function module index exceeds ABI range",
                    )
                })?;
                let declaration_index = u32::try_from(declaration.item_index).map_err(|_| {
                    fail(
                        Some(instruction.source),
                        "native function declaration index exceeds ABI range",
                    )
                })?;
                let function = VjValue::function_id(module_index, declaration_index);
                builder.ins().iconst(types::I64, function.payload as i64)
            } else {
                if native_value_tag(program, input.value.ty) != native_value_tag(program, result.ty)
                {
                    return Err(fail(
                        Some(instruction.source),
                        "native phi input has a different checked ABI representation",
                    ));
                }
                use_value(&mut builder, &value_variables, input.value.id, function)
                    .map_err(|message| fail(Some(instruction.source), &message))?
            };
            let variable = value_variables
                .get(result.id.0)
                .copied()
                .ok_or_else(|| fail(Some(instruction.source), "phi result identity is invalid"))?;
            builder.def_var(variable, value);
        }
        let target_block = blocks
            .get(&target)
            .copied()
            .ok_or_else(|| fail(None, "phi edge target has no native block"))?;
        builder.ins().jump(target_block, &[]);
    }

    builder.switch_to_block(error_block);
    // Every generated error edge must be observable as a failed activation.
    // Several edges are reached for locally detected invalid control flow
    // (for example an unrecognized resume state) and do not pass through a
    // helper that has already set `NativeRuntimeContext::status`. Leaving the
    // status at OK made the entry wrapper publish the zero return payload as
    // a successful language value.
    let status_offset = i32::try_from(std::mem::offset_of!(NativeRuntimeContext, status))
        .map_err(|_| fail(None, "native context status offset exceeds Cranelift range"))?;
    let status = builder.ins().load(
        types::I32,
        MemFlagsData::trusted(),
        native_context,
        status_offset,
    );
    let status_is_ok = builder.ins().icmp_imm_s(IntCC::Equal, status, 0);
    let mark_failed = builder.create_block();
    let preserve_status = builder.create_block();
    builder
        .ins()
        .brif(status_is_ok, mark_failed, &[], preserve_status, &[]);
    builder.switch_to_block(mark_failed);
    let failed_status = builder
        .ins()
        .iconst(types::I32, i64::from(VjStatus::FAILED.0));
    builder.ins().store(
        MemFlagsData::trusted(),
        failed_status,
        native_context,
        status_offset,
    );
    builder.ins().jump(preserve_status, &[]);
    builder.switch_to_block(preserve_status);
    if let Some(root_layout) = &native_roots {
        unlink_native_safepoint_roots(function, native_context, root_layout, &mut builder)?;
    }
    let zero = builder.ins().iconst(types::I64, 0);
    builder.ins().return_(&[zero]);

    builder.seal_all_blocks();
    builder.finalize(frontend_config);
    Ok(())
}

fn append_native_inline_record_roots(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    source: crate::syntax::Span,
    layouts: &crate::native_frame_layout::NativeFrameLayoutRegistry,
    pointer_type: types::Type,
    record_type: crate::types::TypeId,
    record_pointer: cranelift_codegen::ir::Value,
    roots: &mut Vec<(
        cranelift_codegen::ir::Value,
        cranelift_codegen::ir::Value,
        cranelift_codegen::ir::Value,
    )>,
    builder: &mut FunctionBuilder<'_>,
) -> Result<(), NativeCompileError> {
    let fail =
        |message: &str| NativeCompileError::new(function.module, Some(source), message.into());
    let layout = layouts
        .record(record_type)
        .ok_or_else(|| fail("live inline record has no checked frame layout"))?;
    if layout.word_types.len() != layout.word_kinds.len() {
        return Err(fail("live inline record word metadata is inconsistent"));
    }
    let base = if pointer_type == types::I64 {
        record_pointer
    } else {
        builder.ins().ireduce(pointer_type, record_pointer)
    };
    for (index, (kind, type_id)) in layout
        .word_kinds
        .iter()
        .zip(layout.word_types.iter())
        .enumerate()
    {
        let byte_offset = index
            .checked_mul(std::mem::size_of::<u64>())
            .and_then(|offset| i32::try_from(offset).ok())
            .ok_or_else(|| fail("inline record word offset exceeds Cranelift range"))?;
        let address = builder.ins().iadd_imm_s(base, i64::from(byte_offset));
        match kind {
            crate::native_frame_layout::NativeFrameWordKind::Scalar => {}
            crate::native_frame_layout::NativeFrameWordKind::Reference => {
                if native_value_tag(program, *type_id) != Some(VJ_VALUE_HEAP_HANDLE) {
                    return Err(fail("inline reference field has no managed-handle ABI tag"));
                }
                let payload = builder
                    .ins()
                    .load(types::I64, MemFlagsData::trusted(), address, 0);
                let tag = builder
                    .ins()
                    .iconst(types::I32, i64::from(VJ_VALUE_HEAP_HANDLE));
                let auxiliary = builder.ins().iconst(types::I32, 0);
                roots.push((tag, auxiliary, payload));
            }
            crate::native_frame_layout::NativeFrameWordKind::TaggedHeader
                if is_native_optional_string(program, *type_id)
                    && layout.word_kinds.get(index + 1)
                        == Some(&crate::native_frame_layout::NativeFrameWordKind::TaggedPayload)
                    && layout.word_types.get(index + 1) == Some(type_id) =>
            {
                let header = builder
                    .ins()
                    .load(types::I64, MemFlagsData::trusted(), address, 0);
                let tag = builder.ins().ireduce(types::I32, header);
                let auxiliary_word = builder.ins().ushr_imm_u(header, 32);
                let auxiliary = builder.ins().ireduce(types::I32, auxiliary_word);
                let payload_address = builder.ins().iadd_imm_s(
                    address,
                    i64::try_from(std::mem::size_of::<u64>())
                        .map_err(|_| fail("tagged payload offset exceeds Cranelift range"))?,
                );
                let payload = builder.ins().load(
                    types::I64,
                    MemFlagsData::trusted(),
                    payload_address,
                    0,
                );
                roots.push((tag, auxiliary, payload));
            }
            crate::native_frame_layout::NativeFrameWordKind::TaggedPayload => {
                if index == 0
                    || layout.word_kinds.get(index - 1)
                        != Some(&crate::native_frame_layout::NativeFrameWordKind::TaggedHeader)
                    || layout.word_types.get(index - 1) != Some(type_id)
                {
                    return Err(fail("tagged inline record payload has no matching header"));
                }
            }
            _ => return Err(fail("live inline record has an unsupported root-bearing field")),
        }
    }
    Ok(())
}

fn store_native_safepoint_roots(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    layouts: &crate::native_frame_layout::NativeFrameLayoutRegistry,
    pointer_type: types::Type,
    source: crate::syntax::Span,
    point: &CfgSafepointLiveness,
    function_target_values: &HashMap<CfgValueId, Vec<DeclarationId>>,
    host_function_values: &HashMap<CfgValueId, ResolvedValue>,
    value_variables: &[Variable],
    enum_constructor_values: &HashMap<CfgValueId, (DeclarationId, usize)>,
    inline_scalar_records: &HashSet<CfgValueId>,
    inline_scalar_record_locals: &HashMap<LocalSlotId, CfgValueId>,
    local_variables: &[Variable],
    shared_cell_slots: &HashSet<usize>,
    shared_cell_handles: &HashMap<usize, Variable>,
    shared_cell_initialized: &HashMap<usize, Variable>,
    root_layout: &NativeRootLayout,
    builder: &mut FunctionBuilder<'_>,
) -> Result<usize, NativeCompileError> {
    let fail =
        |message: &str| NativeCompileError::new(function.module, Some(source), message.into());
    #[cfg(feature = "execution-diagnostics")]
    if function.module.index() == 12 && (5_500..8_000).contains(&source.start) {
        eprintln!(
            "[VJ_NATIVE_WITH_POLICIES_ROOT_LAYOUT] function={:?} source={} block={} instruction={} live_slots={:?} live_values={:?}",
            function.declaration,
            source.start,
            point.block.0,
            point.instruction_index,
            point
                .live_slots
                .iter()
                .map(|local| (local.slot.0, local.binding, program.types().get(local.ty)))
                .collect::<Vec<_>>(),
            point
                .live_values
                .iter()
                .map(|value| (value.id, program.types().get(value.ty)))
                .collect::<Vec<_>>(),
        );
    }
    #[cfg(feature = "execution-diagnostics")]
    if source.start == 12_630
        && function.module.index() == 12
        && function
            .declaration
            .is_some_and(|declaration| declaration.item_index == 21)
    {
        eprintln!(
            "[VJ_NATIVE_SAFETYPOINT_CFG_ROOT_LAYOUT] block={} instruction={} live_slots={:?} live_values={:?} inline_locals={:?} inline_values={:?}",
            point.block.0,
            point.instruction_index,
            point
                .live_slots
                .iter()
                .map(|local| (local.slot.0, local.binding, program.types().get(local.ty)))
                .collect::<Vec<_>>(),
            point
                .live_values
                .iter()
                .map(|value| (value.id, program.types().get(value.ty)))
                .collect::<Vec<_>>(),
            point
                .live_slots
                .iter()
                .map(|local| (
                    local.slot.0,
                    inline_scalar_record_locals.contains_key(&local.slot),
                    layouts.reference_word_offsets(local.ty)
                ))
                .collect::<Vec<_>>(),
            point
                .live_values
                .iter()
                .map(|value| (
                    value.id,
                    inline_scalar_records.contains(&value.id),
                    layouts.reference_word_offsets(value.ty)
                ))
                .collect::<Vec<_>>(),
        );
    }
    let extra_cell_roots = point
        .live_slots
        .iter()
        .filter(|local| shared_cell_slots.contains(&local.slot.0))
        .count();
    let mut roots =
        Vec::with_capacity(point.live_slots.len() + extra_cell_roots + point.live_values.len());
    for local in &point.live_slots {
        if inline_scalar_record_locals.contains_key(&local.slot) {
            let variable = local_variables
                .get(local.slot.0)
                .copied()
                .ok_or_else(|| fail("live inline record local is outside the native function"))?;
            append_native_inline_record_roots(
                program,
                function,
                source,
                layouts,
                pointer_type,
                local.ty,
                builder.use_var(variable),
                &mut roots,
                builder,
            )?;
            continue;
        }
        let tag = if is_builtin(program, Some(local.ty), BuiltinType::Any) {
            let targets =
                local_callable_targets(function, local.slot, Some(function_target_values));
            native_callable_representation(program, targets.as_deref())
        } else {
            native_value_tag(program, local.ty)
        }
        .ok_or_else(|| fail("live local at native safepoint has no supported ABI value tag"))?;
        let variable = local_variables
            .get(local.slot.0)
            .copied()
            .ok_or_else(|| fail("live local slot is outside the native function"))?;
        let payload = builder.use_var(variable);
        if shared_cell_slots.contains(&local.slot.0) {
            let initialized = shared_cell_initialized
                .get(&local.slot.0)
                .copied()
                .ok_or_else(|| fail("shared local has no cell initialization flag"))?;
            let handle = shared_cell_handles
                .get(&local.slot.0)
                .copied()
                .ok_or_else(|| fail("shared local has no cell handle slot"))?;
            let initialized = builder.use_var(initialized);
            let initialized = builder.ins().icmp_imm_s(IntCC::NotEqual, initialized, 0);
            let null_tag = builder.ins().iconst(types::I32, i64::from(VJ_VALUE_NULL));
            let value_tag = builder.ins().iconst(types::I32, i64::from(tag));
            let cell_tag = builder
                .ins()
                .iconst(types::I32, i64::from(VJ_VALUE_HEAP_HANDLE));
            roots.push((
                builder.ins().select(initialized, null_tag, value_tag),
                builder.ins().iconst(types::I32, 0),
                payload,
            ));
            roots.push((
                builder.ins().select(initialized, cell_tag, null_tag),
                builder.ins().iconst(types::I32, 0),
                builder.use_var(handle),
            ));
        } else {
            roots.push((
                builder.ins().iconst(types::I32, i64::from(tag)),
                builder.ins().iconst(types::I32, 0),
                payload,
            ));
        }
    }
    for value in &point.live_values {
        if inline_scalar_records.contains(&value.id) {
            append_native_inline_record_roots(
                program,
                function,
                source,
                layouts,
                pointer_type,
                value.ty,
                use_value(builder, value_variables, value.id, function)
                    .map_err(|message| fail(&message))?,
                &mut roots,
                builder,
            )?;
            continue;
        }
        if enum_constructor_values.contains_key(&value.id) {
            continue;
        }
        let tag = if host_function_values.contains_key(&value.id) {
            crate::native_abi::VJ_VALUE_HOST_FUNCTION_ID
        } else if is_function_type(program, value.ty) {
            // A checked function value uses the scalar FUNCTION_ID ABI tag
            // whether or not static target analysis can enumerate its target.
            // C++ frame decoding follows the same type-directed rule; target
            // admission belongs to call lowering, not safepoint root layout.
            VJ_VALUE_FUNCTION_ID
        } else {
            native_value_tag_with_targets(program, function, value, function_target_values)
                .ok_or_else(|| {
                    fail(&format!(
                        "live SSA value {:?} of checked type {:?} at native safepoint has no supported ABI value tag",
                        value.id,
                        program.types().get(value.ty)
                    ))
                })?
        };
        let payload = use_value(builder, value_variables, value.id, function)
            .map_err(|message| fail(&message))?;
        roots.push((
            builder.ins().iconst(types::I32, i64::from(tag)),
            builder.ins().iconst(types::I32, 0),
            payload,
        ));
    }
    if roots.len() > root_layout.capacity {
        return Err(fail(
            "native safepoint root set exceeds its stack-map capacity",
        ));
    }
    let count_offset = i32::try_from(std::mem::offset_of!(NativeSafepointRoots, value_count))
        .map_err(|_| fail("native root count offset exceeds ABI range"))?;
    for (index, (tag, auxiliary, payload)) in roots.iter().copied().enumerate() {
        let base = index
            .checked_mul(std::mem::size_of::<VjValue>())
            .and_then(|offset| i32::try_from(offset).ok())
            .ok_or_else(|| fail("native root value offset exceeds Cranelift range"))?;
        let record = builder
            .ins()
            .iadd_imm_s(root_layout.values_pointer, i64::from(base));
        builder.ins().store(MemFlagsData::trusted(), tag, record, 0);
        builder
            .ins()
            .store(MemFlagsData::trusted(), auxiliary, record, 4);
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
    #[cfg(feature = "execution-diagnostics")]
    {
        let source_marker = u32::try_from(source.start)
            .ok()
            .and_then(|start| start.checked_add(1))
            .ok_or_else(|| fail("native safepoint source offset exceeds diagnostic ABI range"))?;
        let source_marker = builder.ins().iconst(types::I32, i64::from(source_marker));
        let source_offset = i32::try_from(std::mem::offset_of!(NativeSafepointRoots, reserved))
            .map_err(|_| fail("native root source offset exceeds ABI range"))?;
        builder.ins().store(
            MemFlagsData::trusted(),
            source_marker,
            root_layout.node_pointer,
            source_offset,
        );
    }
    Ok(roots.len())
}

fn append_native_safepoint_root(
    function: &TypedCfgFunction,
    source: crate::syntax::Span,
    root_layout: Option<&NativeRootLayout>,
    root_index: usize,
    tag: u32,
    payload: cranelift_codegen::ir::Value,
    builder: &mut FunctionBuilder<'_>,
) -> Result<(), NativeCompileError> {
    let fail =
        |message: &str| NativeCompileError::new(function.module, Some(source), message.into());
    let root_layout = root_layout.ok_or_else(|| {
        fail("native closure capture temporary has no published safepoint root layout")
    })?;
    if root_index >= root_layout.capacity {
        return Err(fail(
            "native closure capture temporaries exceed safepoint root capacity",
        ));
    }
    let base = root_index
        .checked_mul(std::mem::size_of::<VjValue>())
        .and_then(|offset| i32::try_from(offset).ok())
        .ok_or_else(|| fail("native temporary root offset exceeds Cranelift range"))?;
    let record = builder
        .ins()
        .iadd_imm_s(root_layout.values_pointer, i64::from(base));
    let tag = builder.ins().iconst(types::I32, i64::from(tag));
    let zero = builder.ins().iconst(types::I32, 0);
    builder.ins().store(MemFlagsData::trusted(), tag, record, 0);
    builder
        .ins()
        .store(MemFlagsData::trusted(), zero, record, 4);
    builder
        .ins()
        .store(MemFlagsData::trusted(), payload, record, 8);
    let count_offset = i32::try_from(std::mem::offset_of!(NativeSafepointRoots, value_count))
        .map_err(|_| fail("native root count offset exceeds ABI range"))?;
    let count = i32::try_from(root_index + 1)
        .map_err(|_| fail("native temporary root count exceeds ABI range"))?;
    let count = builder.ins().iconst(types::I32, i64::from(count));
    builder.ins().store(
        MemFlagsData::trusted(),
        count,
        root_layout.node_pointer,
        count_offset,
    );
    Ok(())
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

#[cfg(feature = "solution-native-baseline")]
#[allow(clippy::too_many_arguments)]
fn lower_native_empty_payload_enum_variant(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    source: crate::syntax::Span,
    result_type: crate::types::TypeId,
    declaration: DeclarationId,
    variant: usize,
    native_context: cranelift_codegen::ir::Value,
    pointer_type: cranelift_codegen::ir::Type,
    module: &mut JITModule,
    enum_construct_id: FuncId,
    error_block: cranelift_codegen::ir::Block,
    builder: &mut FunctionBuilder<'_>,
) -> Result<cranelift_codegen::ir::Value, NativeCompileError> {
    let fail =
        |message: &str| NativeCompileError::new(function.module, Some(source), message.to_owned());
    if !is_native_payload_enum(program, result_type)
        || program.enum_variant_payload_count(declaration, variant) != Some(0)
        || !matches!(
            program.types().get(result_type),
            Ok(TypeKind::Nominal { declaration: actual, .. })
                if *actual == declaration
        )
    {
        return Err(fail(
            "native empty-payload enum value has an invalid checked type",
        ));
    }
    let module_index = u32::try_from(declaration.module.index())
        .map_err(|_| fail("native enum module identity exceeds ABI range"))?;
    let item_index = u32::try_from(declaration.item_index)
        .map_err(|_| fail("native enum declaration identity exceeds ABI range"))?;
    let variant = u32::try_from(variant)
        .map_err(|_| fail("native enum variant identity exceeds ABI range"))?;
    let module_index = builder.ins().iconst(types::I32, i64::from(module_index));
    let item_index = builder.ins().iconst(types::I32, i64::from(item_index));
    let variant = builder.ins().iconst(types::I32, i64::from(variant));
    let type_index = builder
        .ins()
        .iconst(types::I32, i64::from(result_type.index()));
    let payloads = builder.ins().iconst(pointer_type, 0);
    let count = builder.ins().iconst(types::I64, 0);
    let helper = module.declare_func_in_func(enum_construct_id, builder.func);
    let call = builder.ins().call(
        helper,
        &[
            native_context,
            module_index,
            item_index,
            variant,
            type_index,
            payloads,
            count,
        ],
    );
    guard_native_status(builder, native_context, error_block);
    builder
        .inst_results(call)
        .first()
        .copied()
        .ok_or_else(|| fail("native enum constructor returned no heap handle"))
}

#[cfg(feature = "solution-native-baseline")]
#[allow(clippy::too_many_arguments)]
fn lower_native_enum_constructor(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    source: crate::syntax::Span,
    constructor_type: crate::types::TypeId,
    result_type: crate::types::TypeId,
    declaration: DeclarationId,
    variant: usize,
    arguments: &[crate::cfg_ir::CfgCallArgument],
    native_context: cranelift_codegen::ir::Value,
    pointer_type: cranelift_codegen::ir::Type,
    module: &mut JITModule,
    enum_construct_id: FuncId,
    error_block: cranelift_codegen::ir::Block,
    builder: &mut FunctionBuilder<'_>,
    value_variables: &[Variable],
) -> Result<cranelift_codegen::ir::Value, NativeCompileError> {
    let fail =
        |message: &str| NativeCompileError::new(function.module, Some(source), message.to_owned());
    let Some(expected_payload_count) = program.enum_variant_payload_count(declaration, variant)
    else {
        return Err(fail("native enum constructor identity is invalid"));
    };
    if expected_payload_count == 0
        || expected_payload_count != arguments.len()
        || arguments.len() > crate::native_values::MAX_NATIVE_STRUCT_FIELDS
        || !matches!(
            program.types().get(result_type),
            Ok(TypeKind::Nominal { declaration: actual, .. })
                if *actual == declaration
        )
    {
        return Err(fail(
            "native enum constructor does not match its checked payload schema",
        ));
    }
    let Ok(TypeKind::Function { parameters, result }) = program.types().get(constructor_type)
    else {
        return Err(fail("native enum constructor has no checked function type"));
    };
    if result != &result_type
        || parameters.len() != arguments.len()
        || arguments
            .iter()
            .zip(parameters)
            .any(|(argument, expected)| argument.value.ty != *expected)
    {
        return Err(fail(
            "native enum constructor arguments do not match their checked types",
        ));
    }
    let byte_size = arguments
        .len()
        .checked_mul(std::mem::size_of::<NativeEnumPayload>())
        .and_then(|size| u32::try_from(size).ok())
        .ok_or_else(|| fail("native enum payload buffer exceeds ABI range"))?;
    let payload_slot = builder.create_sized_stack_slot(StackSlotData::new(
        StackSlotKind::ExplicitSlot,
        byte_size,
        3,
    ));
    for (index, argument) in arguments.iter().enumerate() {
        let value = argument.value;
        let tag = native_struct_field_value_tag(program, function, &value)
            .filter(|tag| {
                matches!(
                    *tag,
                    VJ_VALUE_NULL
                        | VJ_VALUE_BOOL
                        | VJ_VALUE_INT
                        | VJ_VALUE_FLOAT64
                        | VJ_VALUE_HEAP_HANDLE
                        | VJ_VALUE_FUNCTION_ID
                        | VJ_VALUE_TASK_HANDLE
                )
            })
            .ok_or_else(|| fail("native enum constructor payload type is unsupported"))?;
        let payload = use_value(builder, value_variables, value.id, function)
            .map_err(|message| fail(&message))?;
        let offset = index
            .checked_mul(std::mem::size_of::<NativeEnumPayload>())
            .and_then(|offset| i32::try_from(offset).ok())
            .ok_or_else(|| fail("native enum payload offset exceeds Cranelift range"))?;
        let record = builder.ins().stack_addr(pointer_type, payload_slot, offset);
        let tag = builder.ins().iconst(types::I32, i64::from(tag));
        let auxiliary = builder.ins().iconst(types::I32, 0);
        let type_index = builder
            .ins()
            .iconst(types::I32, i64::from(value.ty.index()));
        let reserved = builder.ins().iconst(types::I32, 0);
        for (value, field_offset) in [(tag, 0), (auxiliary, 4), (type_index, 8), (reserved, 12)] {
            builder
                .ins()
                .store(MemFlagsData::trusted(), value, record, field_offset);
        }
        builder.ins().store(
            MemFlagsData::trusted(),
            payload,
            record,
            i32::try_from(std::mem::offset_of!(NativeEnumPayload, value_payload))
                .map_err(|_| fail("native enum payload field offset exceeds Cranelift range"))?,
        );
    }
    let module_index = u32::try_from(declaration.module.index())
        .map_err(|_| fail("native enum module identity exceeds ABI range"))?;
    let item_index = u32::try_from(declaration.item_index)
        .map_err(|_| fail("native enum declaration identity exceeds ABI range"))?;
    let variant = u32::try_from(variant)
        .map_err(|_| fail("native enum variant identity exceeds ABI range"))?;
    let module_index = builder.ins().iconst(types::I32, i64::from(module_index));
    let item_index = builder.ins().iconst(types::I32, i64::from(item_index));
    let variant = builder.ins().iconst(types::I32, i64::from(variant));
    let type_index = builder
        .ins()
        .iconst(types::I32, i64::from(result_type.index()));
    let payloads = builder.ins().stack_addr(pointer_type, payload_slot, 0);
    let count = i64::try_from(arguments.len())
        .map_err(|_| fail("native enum payload count exceeds ABI range"))?;
    let count = builder.ins().iconst(types::I64, count);
    let helper = module.declare_func_in_func(enum_construct_id, builder.func);
    let call = builder.ins().call(
        helper,
        &[
            native_context,
            module_index,
            item_index,
            variant,
            type_index,
            payloads,
            count,
        ],
    );
    guard_native_status(builder, native_context, error_block);
    builder
        .inst_results(call)
        .first()
        .copied()
        .ok_or_else(|| fail("native enum constructor returned no value"))
}

fn native_phi_edge_target(
    function: &TypedCfgFunction,
    predecessor: CfgBlockId,
    target: CfgBlockId,
    blocks: &HashMap<CfgBlockId, Block>,
    builder: &mut FunctionBuilder<'_>,
    phi_edges: &mut Vec<(Block, CfgBlockId, CfgBlockId)>,
) -> Result<Block, &'static str> {
    let native_target = blocks
        .get(&target)
        .copied()
        .ok_or("CFG successor has no native block")?;
    let has_phi = function
        .blocks
        .iter()
        .find(|block| block.id == target)
        .is_some_and(|block| {
            block
                .instructions
                .iter()
                .any(|instruction| matches!(&instruction.kind, CfgInstructionKind::Phi(_)))
        });
    if !has_phi {
        return Ok(native_target);
    }
    let edge = builder.create_block();
    phi_edges.push((edge, predecessor, target));
    Ok(edge)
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
    } else if is_builtin(program, Some(ty), BuiltinType::Float) {
        Some(VJ_VALUE_FLOAT64)
    } else if is_builtin(program, Some(ty), BuiltinType::Void) {
        Some(VJ_VALUE_NULL)
    } else if is_builtin(program, Some(ty), BuiltinType::String) {
        #[cfg(feature = "solution-native-baseline")]
        {
            Some(VJ_VALUE_HEAP_HANDLE)
        }
        #[cfg(not(feature = "solution-native-baseline"))]
        {
            None
        }
    } else if is_builtin(program, Some(ty), BuiltinType::Bytes)
        || is_native_optional_heap_value(program, ty)
    {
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
    } else if is_native_int_array(program, ty) {
        #[cfg(feature = "solution-native-baseline")]
        {
            Some(VJ_VALUE_HEAP_HANDLE)
        }
        #[cfg(not(feature = "solution-native-baseline"))]
        {
            None
        }
    } else if is_native_string_array(program, ty) {
        #[cfg(feature = "solution-native-baseline")]
        {
            Some(VJ_VALUE_HEAP_HANDLE)
        }
        #[cfg(not(feature = "solution-native-baseline"))]
        {
            None
        }
    } else if is_native_function_array(program, ty) {
        #[cfg(feature = "solution-native-baseline")]
        {
            Some(VJ_VALUE_HEAP_HANDLE)
        }
        #[cfg(not(feature = "solution-native-baseline"))]
        {
            None
        }
    } else if is_native_struct_array(program, ty) {
        #[cfg(feature = "solution-native-baseline")]
        {
            Some(VJ_VALUE_HEAP_HANDLE)
        }
        #[cfg(not(feature = "solution-native-baseline"))]
        {
            None
        }
    } else if is_native_generic_array(program, ty) {
        #[cfg(feature = "solution-native-baseline")]
        {
            Some(VJ_VALUE_HEAP_HANDLE)
        }
        #[cfg(not(feature = "solution-native-baseline"))]
        {
            None
        }
    } else if is_native_supported_struct(program, ty) {
        #[cfg(feature = "solution-native-baseline")]
        {
            Some(VJ_VALUE_HEAP_HANDLE)
        }
        #[cfg(not(feature = "solution-native-baseline"))]
        {
            None
        }
    } else if is_native_unit_enum(program, ty) {
        Some(VJ_VALUE_INT)
    } else if is_native_payload_enum(program, ty) {
        #[cfg(feature = "solution-native-baseline")]
        {
            Some(VJ_VALUE_HEAP_HANDLE)
        }
        #[cfg(not(feature = "solution-native-baseline"))]
        {
            None
        }
    } else {
        None
    }
}

#[cfg(feature = "solution-native-baseline")]
fn native_global_storage_type_supported(
    program: &TypedCfgProgram<'_>,
    ty: crate::types::TypeId,
) -> bool {
    is_builtin(program, Some(ty), BuiltinType::Int)
        || is_builtin(program, Some(ty), BuiltinType::Bool)
        || is_builtin(program, Some(ty), BuiltinType::Float)
        || is_builtin(program, Some(ty), BuiltinType::String)
        || is_builtin(program, Some(ty), BuiltinType::Bytes)
        || is_native_int_array(program, ty)
        || is_native_string_array(program, ty)
        || is_native_struct_array(program, ty)
        || is_native_generic_array(program, ty)
        || is_native_optional_string(program, ty)
        || is_native_supported_struct(program, ty)
}

/// Unit enums have no payload to root or transfer. Their checked variant index
/// is therefore the complete native representation.
fn is_native_unit_enum(program: &TypedCfgProgram<'_>, ty: crate::types::TypeId) -> bool {
    let Ok(TypeKind::Nominal {
        declaration,
        arguments,
    }) = program.types().get(ty)
    else {
        return false;
    };
    arguments.is_empty() && native_unit_enum_variant_count(program, *declaration).is_some()
}

fn native_unit_enum_variant_count(
    program: &TypedCfgProgram<'_>,
    declaration: DeclarationId,
) -> Option<usize> {
    let variants = native_enum_payload_counts(program, declaration)?;
    variants
        .iter()
        .all(|payload_count| *payload_count == 0)
        .then_some(variants.len())
}

fn native_enum_payload_counts<'program>(
    program: &'program TypedCfgProgram<'_>,
    declaration: DeclarationId,
) -> Option<&'program [usize]> {
    program
        .enum_payload_layout(declaration)
        .filter(|variants| !variants.is_empty())
}

fn native_type_contains_unresolved_variable(
    types: &crate::types::TypeStore,
    ty: crate::types::TypeId,
) -> bool {
    match types.get(ty) {
        Ok(TypeKind::Variable(_)) | Err(_) => true,
        Ok(TypeKind::Nominal { arguments, .. } | TypeKind::Union(arguments)) => arguments
            .iter()
            .any(|argument| native_type_contains_unresolved_variable(types, *argument)),
        Ok(
            TypeKind::Array(inner)
            | TypeKind::Pointer(inner)
            | TypeKind::Optional(inner)
            | TypeKind::Task(inner),
        ) => native_type_contains_unresolved_variable(types, *inner),
        Ok(TypeKind::Function { parameters, result }) => {
            parameters
                .iter()
                .any(|parameter| native_type_contains_unresolved_variable(types, *parameter))
                || native_type_contains_unresolved_variable(types, *result)
        }
        Ok(TypeKind::Builtin(_)) => false,
    }
}

fn is_native_payload_enum(program: &TypedCfgProgram<'_>, ty: crate::types::TypeId) -> bool {
    let Ok(TypeKind::Nominal {
        declaration,
        arguments,
    }) = program.types().get(ty)
    else {
        return false;
    };
    !arguments
        .iter()
        .any(|argument| native_type_contains_unresolved_variable(program.types(), *argument))
        && native_enum_payload_counts(program, *declaration)
            .is_some_and(|variants| variants.iter().any(|count| *count > 0))
}

fn is_native_optional_string(program: &TypedCfgProgram<'_>, ty: crate::types::TypeId) -> bool {
    matches!(
        program.types().get(ty),
        Ok(TypeKind::Optional(inner)) if is_builtin(program, Some(*inner), BuiltinType::String)
    )
}

pub(crate) fn is_native_optional_int(
    program: &TypedCfgProgram<'_>,
    ty: crate::types::TypeId,
) -> bool {
    matches!(
        program.types().get(ty),
        Ok(TypeKind::Optional(inner)) if is_builtin(program, Some(*inner), BuiltinType::Int)
    )
}

fn native_optional_heap_inner_type(
    program: &TypedCfgProgram<'_>,
    ty: crate::types::TypeId,
) -> Option<crate::types::TypeId> {
    let Ok(TypeKind::Optional(inner)) = program.types().get(ty) else {
        return None;
    };
    if matches!(program.types().get(*inner), Ok(TypeKind::Optional(_)))
        || native_value_tag(program, *inner) != Some(VJ_VALUE_HEAP_HANDLE)
    {
        return None;
    }
    Some(*inner)
}

fn is_native_optional_heap_value(program: &TypedCfgProgram<'_>, ty: crate::types::TypeId) -> bool {
    native_optional_heap_inner_type(program, ty).is_some() || is_native_optional_int(program, ty)
}

#[cfg(feature = "solution-native-baseline")]
fn is_native_int_array(program: &TypedCfgProgram<'_>, ty: crate::types::TypeId) -> bool {
    matches!(
        program.types().get(ty),
        Ok(TypeKind::Array(element)) if is_builtin(program, Some(*element), BuiltinType::Int)
    )
}

#[cfg(feature = "solution-native-baseline")]
fn is_native_string_array(program: &TypedCfgProgram<'_>, ty: crate::types::TypeId) -> bool {
    matches!(
        program.types().get(ty),
        Ok(TypeKind::Array(element)) if is_builtin(program, Some(*element), BuiltinType::String)
    )
}

#[cfg(feature = "solution-native-baseline")]
fn is_native_function_array(program: &TypedCfgProgram<'_>, ty: crate::types::TypeId) -> bool {
    matches!(
        program.types().get(ty),
        Ok(TypeKind::Array(element)) if is_function_type(program, *element)
    )
}

#[cfg(not(feature = "solution-native-baseline"))]
fn is_native_int_array(_program: &TypedCfgProgram<'_>, _ty: crate::types::TypeId) -> bool {
    false
}

#[cfg(not(feature = "solution-native-baseline"))]
fn is_native_string_array(_program: &TypedCfgProgram<'_>, _ty: crate::types::TypeId) -> bool {
    false
}

#[cfg(not(feature = "solution-native-baseline"))]
fn is_native_function_array(_program: &TypedCfgProgram<'_>, _ty: crate::types::TypeId) -> bool {
    false
}

#[cfg(feature = "solution-native-baseline")]
fn is_native_struct_array(program: &TypedCfgProgram<'_>, ty: crate::types::TypeId) -> bool {
    matches!(
        program.types().get(ty),
        Ok(TypeKind::Array(element)) if is_native_supported_array_element_struct(program, *element)
    )
}

#[cfg(not(feature = "solution-native-baseline"))]
fn is_native_struct_array(_program: &TypedCfgProgram<'_>, _ty: crate::types::TypeId) -> bool {
    false
}

#[cfg(feature = "solution-native-baseline")]
fn is_native_generic_array(program: &TypedCfgProgram<'_>, ty: crate::types::TypeId) -> bool {
    let Ok(TypeKind::Array(element)) = program.types().get(ty) else {
        return false;
    };
    !is_native_int_array(program, ty)
        && !is_native_string_array(program, ty)
        && !is_native_struct_array(program, ty)
        && !matches!(
            program.types().get(*element),
            Ok(TypeKind::Nominal { arguments, .. })
                if !arguments.is_empty() && is_native_supported_struct(program, *element)
        )
        && native_value_tag(program, *element).is_some()
}

#[cfg(not(feature = "solution-native-baseline"))]
fn is_native_generic_array(_program: &TypedCfgProgram<'_>, _ty: crate::types::TypeId) -> bool {
    false
}

#[cfg(feature = "solution-native-baseline")]
thread_local! {
    static ACTIVE_NATIVE_STRUCT_SUPPORT: std::cell::RefCell<HashSet<(usize, crate::types::TypeId)>> =
        std::cell::RefCell::new(HashSet::new());
    static NATIVE_STRUCT_SUPPORT_CACHE: std::cell::RefCell<Option<HashMap<(usize, crate::types::TypeId), Option<bool>>>> =
        const { std::cell::RefCell::new(None) };
    static NATIVE_ARRAY_ELEMENT_STRUCT_CACHE: std::cell::RefCell<Option<HashMap<(usize, crate::types::TypeId), bool>>> =
        const { std::cell::RefCell::new(None) };
}

#[cfg(feature = "solution-native-baseline")]
struct NativeStructSupportScope {
    owns_cache: bool,
}

#[cfg(feature = "solution-native-baseline")]
impl NativeStructSupportScope {
    fn new() -> Self {
        let owns_cache = NATIVE_STRUCT_SUPPORT_CACHE.with(|cache| {
            let mut cache = cache.borrow_mut();
            if cache.is_none() {
                *cache = Some(HashMap::new());
                true
            } else {
                false
            }
        });
        if owns_cache {
            NATIVE_ARRAY_ELEMENT_STRUCT_CACHE.with(|cache| {
                cache.replace(Some(HashMap::new()));
            });
        }
        Self { owns_cache }
    }
}

#[cfg(feature = "solution-native-baseline")]
impl Drop for NativeStructSupportScope {
    fn drop(&mut self) {
        if self.owns_cache {
            NATIVE_STRUCT_SUPPORT_CACHE.with(|cache| {
                cache.replace(None);
            });
            NATIVE_ARRAY_ELEMENT_STRUCT_CACHE.with(|cache| {
                cache.replace(None);
            });
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
fn is_native_supported_struct(program: &TypedCfgProgram<'_>, ty: crate::types::TypeId) -> bool {
    let key = (std::ptr::from_ref(program).addr(), ty);
    let already_resolved = NATIVE_STRUCT_SUPPORT_CACHE.with(|cache| {
        let mut cache = cache.borrow_mut();
        let Some(cache) = cache.as_mut() else {
            return None;
        };
        match cache.get(&key).copied() {
            Some(Some(supported)) => Some(Some(supported)),
            Some(None) => Some(Some(false)),
            None => {
                cache.insert(key, None);
                Some(None)
            }
        }
    });
    if let Some(Some(supported)) = already_resolved {
        return supported;
    }
    if !ACTIVE_NATIVE_STRUCT_SUPPORT.with(|active| active.borrow_mut().insert(key)) {
        return false;
    }
    let supported = is_native_supported_struct_inner(program, ty);
    ACTIVE_NATIVE_STRUCT_SUPPORT.with(|active| {
        active.borrow_mut().remove(&key);
    });
    NATIVE_STRUCT_SUPPORT_CACHE.with(|cache| {
        if let Some(cache) = cache.borrow_mut().as_mut() {
            cache.insert(key, Some(supported));
        }
    });
    supported
}

#[cfg(feature = "solution-native-baseline")]
fn is_native_supported_struct_inner(
    program: &TypedCfgProgram<'_>,
    ty: crate::types::TypeId,
) -> bool {
    if is_native_supported_array_element_struct(program, ty)
        || is_native_supported_external_struct(program, ty)
    {
        return true;
    }
    let Ok(TypeKind::Nominal {
        declaration,
        arguments: _,
    }) = program.types().get(ty)
    else {
        return false;
    };
    for module in program.modules.iter() {
        for function in module
            .functions
            .iter()
            .chain(&module.closures)
            .chain(module.initializer.iter())
        {
            for instruction in function.blocks.iter().flat_map(|block| &block.instructions) {
                let (
                    Some(result),
                    CfgInstructionKind::MakeStruct {
                        declaration: made_declaration,
                        fields,
                    },
                ) = (instruction.result, &instruction.kind)
                else {
                    continue;
                };
                if result.ty == ty
                    && made_declaration == declaration
                    && fields.len() <= crate::native_values::MAX_NATIVE_STRUCT_FIELDS
                    && fields.iter().all(|(_, _, value)| {
                        native_struct_field_value_supported(program, function, value)
                    })
                {
                    return true;
                }
            }
        }
    }
    for function in program
        .modules
        .iter()
        .flat_map(|module| module.functions.iter().chain(&module.closures))
    {
        for instruction in function.blocks.iter().flat_map(|block| &block.instructions) {
            let (Some(result), CfgInstructionKind::StructField { receiver, .. }) =
                (instruction.result, &instruction.kind)
            else {
                continue;
            };
            if receiver.ty == ty
                && native_leaf_struct_field_value_supported(program, function, &result)
            {
                return true;
            }
        }
    }
    false
}

#[cfg(feature = "solution-native-baseline")]
fn is_native_supported_external_struct(
    program: &TypedCfgProgram<'_>,
    ty: crate::types::TypeId,
) -> bool {
    let Ok(TypeKind::Nominal {
        declaration,
        arguments,
    }) = program.types().get(ty)
    else {
        return false;
    };
    if !arguments.is_empty() {
        return false;
    }
    program.host_modules.iter().any(|module| {
        module.spec.nominal_types.iter().any(|key| {
            program.types().external_nominal_type_id(key) == Some(ty)
                && program.types().external_nominal_declaration(key) == Some(*declaration)
                && matches!(
                    program.types().external_nominal_layout(key),
                    Some(ExternalNominalLayout::Struct(fields))
                        if fields.len() <= crate::native_values::MAX_NATIVE_STRUCT_FIELDS
                            && fields.iter().all(|field| {
                                is_builtin(program, Some(field.ty), BuiltinType::Int)
                                    || is_builtin(program, Some(field.ty), BuiltinType::Bool)
                                    || is_builtin(program, Some(field.ty), BuiltinType::String)
                                    || is_builtin(program, Some(field.ty), BuiltinType::Bytes)
                                    || is_native_optional_string(program, field.ty)
                            })
                )
        })
    })
}

#[cfg(not(feature = "solution-native-baseline"))]
fn is_native_supported_external_struct(
    _program: &TypedCfgProgram<'_>,
    _ty: crate::types::TypeId,
) -> bool {
    false
}

#[cfg(feature = "solution-native-baseline")]
fn is_native_supported_array_element_struct(
    program: &TypedCfgProgram<'_>,
    ty: crate::types::TypeId,
) -> bool {
    let key = (std::ptr::from_ref(program).addr(), ty);
    let cached = NATIVE_ARRAY_ELEMENT_STRUCT_CACHE.with(|cache| {
        cache
            .borrow()
            .as_ref()
            .and_then(|cache| cache.get(&key).copied())
    });
    if let Some(supported) = cached {
        return supported;
    }

    let supported = native_supported_array_element_struct_uncached(program, ty);
    NATIVE_ARRAY_ELEMENT_STRUCT_CACHE.with(|cache| {
        if let Some(cache) = cache.borrow_mut().as_mut() {
            cache.insert(key, supported);
        }
    });
    supported
}

#[cfg(feature = "solution-native-baseline")]
fn native_supported_array_element_struct_uncached(
    program: &TypedCfgProgram<'_>,
    ty: crate::types::TypeId,
) -> bool {
    let Ok(TypeKind::Nominal {
        declaration,
        arguments,
    }) = program.types().get(ty)
    else {
        return false;
    };
    if !arguments.is_empty() {
        return false;
    }
    program.modules.iter().any(|module| {
        module
            .functions
            .iter()
            .chain(&module.closures)
            .chain(module.initializer.iter())
            .any(|function| {
                function
                    .blocks
                    .iter()
                    .flat_map(|block| &block.instructions)
                    .any(|instruction| {
                        let (
                            Some(result),
                            CfgInstructionKind::MakeStruct {
                                declaration: made_declaration,
                                fields,
                            },
                        ) = (instruction.result, &instruction.kind)
                        else {
                            return false;
                        };
                        result.ty == ty
                            && made_declaration == declaration
                            && fields.len() <= crate::native_values::MAX_NATIVE_STRUCT_FIELDS
                            && fields.iter().all(|(_, _, value)| {
                                native_leaf_struct_field_value_supported(program, function, value)
                            })
                    })
            })
    })
}

#[cfg(not(feature = "solution-native-baseline"))]
fn is_native_supported_array_element_struct(
    _program: &TypedCfgProgram<'_>,
    _ty: crate::types::TypeId,
) -> bool {
    false
}

#[cfg(not(feature = "solution-native-baseline"))]
fn is_native_supported_struct(_program: &TypedCfgProgram<'_>, _ty: crate::types::TypeId) -> bool {
    false
}

#[cfg(feature = "solution-native-baseline")]
fn native_struct_field_value_supported(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    value: &crate::cfg_ir::CfgValue,
) -> bool {
    match native_struct_field_value_tag(program, function, value) {
        Some(VJ_VALUE_NULL) => is_native_optional_heap_value(program, value.ty),
        Some(VJ_VALUE_INT) => {
            is_builtin(program, Some(value.ty), BuiltinType::Int)
                || is_native_unit_enum(program, value.ty)
        }
        Some(VJ_VALUE_BOOL) => is_builtin(program, Some(value.ty), BuiltinType::Bool),
        Some(VJ_VALUE_FUNCTION_ID) => is_function_type(program, value.ty),
        Some(VJ_VALUE_HEAP_HANDLE) => {
            is_builtin(program, Some(value.ty), BuiltinType::String)
                || is_builtin(program, Some(value.ty), BuiltinType::Bytes)
                || is_native_optional_heap_value(program, value.ty)
                || is_native_int_array(program, value.ty)
                || is_native_string_array(program, value.ty)
                || is_native_struct_array(program, value.ty)
                || is_native_generic_array(program, value.ty)
                || is_native_payload_enum(program, value.ty)
                || is_builtin(program, Some(value.ty), BuiltinType::Float)
                || is_native_supported_external_struct(program, value.ty)
                || is_native_supported_struct(program, value.ty)
                || (is_function_type(program, value.ty)
                    && native_value_is_capturing_closure(function, value))
        }
        _ => false,
    }
}

#[cfg(feature = "solution-native-baseline")]
fn native_struct_field_value_tag(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    value: &crate::cfg_ir::CfgValue,
) -> Option<u32> {
    let definition = function
        .blocks
        .iter()
        .flat_map(|block| &block.instructions)
        .find(|instruction| {
            instruction
                .result
                .is_some_and(|result| result.id == value.id)
        })?;
    if matches!(
        &definition.kind,
        CfgInstructionKind::Literal(CfgLiteral::Null)
    ) && is_native_optional_heap_value(program, value.ty)
    {
        Some(VJ_VALUE_NULL)
    } else if is_function_type(program, value.ty) {
        Some(VJ_VALUE_FUNCTION_ID)
    } else {
        native_value_tag(program, value.ty)
    }
}

#[cfg(feature = "solution-native-baseline")]
fn native_value_tag_with_targets(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    value: &crate::cfg_ir::CfgValue,
    function_targets: &HashMap<CfgValueId, Vec<DeclarationId>>,
) -> Option<u32> {
    if !is_function_type(program, value.ty)
        && !is_builtin(program, Some(value.ty), BuiltinType::Any)
    {
        return native_struct_field_value_tag(program, function, value);
    }
    let targets = function_targets.get(&value.id)?.as_slice();
    native_callable_representation(program, Some(targets))
}

fn native_callable_representation(
    program: &TypedCfgProgram<'_>,
    targets: Option<&[DeclarationId]>,
) -> Option<u32> {
    let targets = targets.filter(|targets| !targets.is_empty())?;
    for declaration in targets {
        find_declaration(program, *declaration)?;
    }
    // Both named functions and closure references use the callable identity
    // word in native locals. The closure marker distinguishes owner-managed
    // handles; safepoint decoding follows the same VjValue representation.
    Some(VJ_VALUE_FUNCTION_ID)
}

#[cfg(feature = "solution-native-baseline")]
fn native_closure_capture_value_tag(
    program: &TypedCfgProgram<'_>,
    capture_type: crate::types::TypeId,
) -> Option<u32> {
    if !is_function_type(program, capture_type) {
        return native_value_tag(program, capture_type).filter(|tag| {
            matches!(
                *tag,
                VJ_VALUE_INT
                    | VJ_VALUE_BOOL
                    | VJ_VALUE_FLOAT64
                    | VJ_VALUE_HEAP_HANDLE
                    | VJ_VALUE_TASK_HANDLE
            )
        });
    }

    Some(VJ_VALUE_FUNCTION_ID)
}

#[cfg(feature = "solution-native-baseline")]
pub(crate) fn native_value_tag_matches_type(
    program: &TypedCfgProgram<'_>,
    ty: crate::types::TypeId,
    tag: u32,
) -> bool {
    if tag == VJ_VALUE_NULL && is_native_optional_heap_value(program, ty) {
        true
    } else if is_function_type(program, ty) {
        matches!(tag, VJ_VALUE_FUNCTION_ID | VJ_VALUE_HEAP_HANDLE)
    } else {
        native_value_tag(program, ty) == Some(tag)
    }
}

#[cfg(feature = "solution-native-baseline")]
fn native_value_is_capturing_closure(
    function: &TypedCfgFunction,
    value: &crate::cfg_ir::CfgValue,
) -> bool {
    function
        .blocks
        .iter()
        .flat_map(|block| &block.instructions)
        .find(|instruction| {
            instruction
                .result
                .is_some_and(|result| result.id == value.id)
        })
        .is_some_and(|instruction| {
            matches!(
                &instruction.kind,
                CfgInstructionKind::MakeClosure { captures, .. } if !captures.is_empty()
            )
        })
}

#[cfg(feature = "solution-native-baseline")]
fn native_leaf_struct_field_value_supported(
    program: &TypedCfgProgram<'_>,
    _function: &TypedCfgFunction,
    value: &crate::cfg_ir::CfgValue,
) -> bool {
    is_builtin(program, Some(value.ty), BuiltinType::Int)
        || is_builtin(program, Some(value.ty), BuiltinType::Bool)
        || is_builtin(program, Some(value.ty), BuiltinType::String)
        || is_builtin(program, Some(value.ty), BuiltinType::Bytes)
        || is_native_optional_string(program, value.ty)
        || is_native_optional_int(program, value.ty)
        || is_native_unit_enum(program, value.ty)
        || is_native_int_array(program, value.ty)
        || is_native_string_array(program, value.ty)
        || is_function_type(program, value.ty)
}

#[cfg(feature = "solution-native-baseline")]
fn native_struct_heap_field_type_supported(
    program: &TypedCfgProgram<'_>,
    ty: crate::types::TypeId,
) -> bool {
    is_function_type(program, ty)
        || is_builtin(program, Some(ty), BuiltinType::String)
        || is_builtin(program, Some(ty), BuiltinType::Bytes)
        || is_native_optional_heap_value(program, ty)
        || is_native_int_array(program, ty)
        || is_native_string_array(program, ty)
        || is_native_struct_array(program, ty)
        || is_native_generic_array(program, ty)
        || is_native_payload_enum(program, ty)
        || is_builtin(program, Some(ty), BuiltinType::Float)
        || is_native_supported_external_struct(program, ty)
        || is_native_supported_struct(program, ty)
}

#[cfg(feature = "solution-native-baseline")]
fn native_struct_null_field_type_supported(
    program: &TypedCfgProgram<'_>,
    ty: crate::types::TypeId,
) -> bool {
    is_native_optional_heap_value(program, ty)
}

#[cfg(feature = "solution-native-baseline")]
fn native_runtime_value_matches_field_type(
    state: &ExecutionState<'_>,
    program: &TypedCfgProgram<'_>,
    value: &RuntimeValue,
    ty: crate::types::TypeId,
) -> bool {
    state.native_value_matches_prevalidated_type(value, ty, program)
}

#[cfg(feature = "solution-native-baseline")]
fn native_abi_value_matches_field_type(
    state: &ExecutionState<'_>,
    program: &TypedCfgProgram<'_>,
    value: VjValue,
    ty: crate::types::TypeId,
) -> bool {
    if is_function_type(program, ty) {
        let arena = state.native_value_arena_id();
        if let Some(closure) = value.as_native_closure_handle(arena) {
            return state
                .decode_native_heap_value(closure)
                .is_ok_and(|decoded| {
                    native_runtime_value_matches_function_type(program, state, &decoded, ty)
                });
        }
        if let Some((module_index, item_index)) = value.as_function_id() {
            return native_function_type_matches(
                program,
                ty,
                DeclarationId {
                    module: ModuleId::from_index(module_index),
                    item_index: item_index as usize,
                },
            );
        }
        if value.tag == VJ_VALUE_HEAP_HANDLE {
            return state.decode_native_heap_value(value).is_ok_and(|decoded| {
                native_runtime_value_matches_function_type(program, state, &decoded, ty)
            });
        }
        return false;
    }

    if let Some(integer) = value.as_integer() {
        if is_builtin(program, Some(ty), BuiltinType::Int) {
            return true;
        }
        return usize::try_from(integer)
            .ok()
            .is_some_and(|variant| native_unit_enum_variant_is_valid(program, ty, variant));
    }
    if value.as_boolean().is_some() {
        return is_builtin(program, Some(ty), BuiltinType::Bool);
    }
    if value.as_float64().is_some() {
        return is_builtin(program, Some(ty), BuiltinType::Float);
    }
    if value.tag == VJ_VALUE_NULL && value.auxiliary == 0 {
        return native_struct_null_field_type_supported(program, ty);
    }
    if value.tag == VJ_VALUE_HEAP_HANDLE && native_struct_heap_field_type_supported(program, ty) {
        return state.native_heap_value_matches_prevalidated_type(value, ty, program);
    }
    false
}

#[cfg(not(feature = "solution-native-baseline"))]
fn native_struct_field_value_supported(
    _program: &TypedCfgProgram<'_>,
    _function: &TypedCfgFunction,
    _value: &crate::cfg_ir::CfgValue,
) -> bool {
    false
}

#[cfg(not(feature = "solution-native-baseline"))]
fn native_struct_heap_field_type_supported(
    _program: &TypedCfgProgram<'_>,
    _ty: crate::types::TypeId,
) -> bool {
    false
}

#[cfg(not(feature = "solution-native-baseline"))]
fn native_struct_null_field_type_supported(
    _program: &TypedCfgProgram<'_>,
    _ty: crate::types::TypeId,
) -> bool {
    false
}

#[cfg(not(feature = "solution-native-baseline"))]
fn native_runtime_value_matches_field_type(
    _state: &ExecutionState<'_>,
    _program: &TypedCfgProgram<'_>,
    _value: &RuntimeValue,
    _ty: crate::types::TypeId,
) -> bool {
    false
}

fn is_function_type(program: &TypedCfgProgram<'_>, ty: crate::types::TypeId) -> bool {
    matches!(program.types().get(ty), Ok(TypeKind::Function { .. }))
}

fn is_task_type(program: &TypedCfgProgram<'_>, ty: crate::types::TypeId) -> bool {
    matches!(program.types().get(ty), Ok(TypeKind::Task(_)))
}

#[cfg(feature = "solution-native-baseline")]
fn normalize_native_result_handle(state: &ExecutionState<'_>, mut value: VjValue) -> VjValue {
    match value.tag {
        VJ_VALUE_TASK_HANDLE if value.auxiliary == 0 => {
            value.auxiliary = state.native_task_arena_id();
        }
        VJ_VALUE_HEAP_HANDLE if value.auxiliary == 0 && value.payload != 0 => {
            value.auxiliary = state.native_value_arena_id();
        }
        _ => {}
    }
    value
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
pub(crate) fn decode_native_result(
    program: &TypedCfgProgram<'_>,
    state: &ExecutionState<'_>,
    mut value: VjValue,
    expected: crate::types::TypeId,
) -> Result<RuntimeValue, RuntimeError> {
    if value.tag == VJ_VALUE_TASK_HANDLE && value.auxiliary == 0 {
        value.auxiliary = state.native_task_arena_id();
    }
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
        Ok(TypeKind::Builtin(BuiltinType::Float)) => value
            .as_float64()
            .map(RuntimeValue::Float)
            .ok_or_else(native_task_result_mismatch),
        #[cfg(feature = "solution-native-baseline")]
        Ok(TypeKind::Builtin(BuiltinType::String)) if value.tag == VJ_VALUE_HEAP_HANDLE => {
            let decoded = state.decode_native_heap_value(value)?;
            if state.native_value_matches_type(&decoded, expected, program.types()) {
                Ok(decoded)
            } else {
                Err(native_task_result_mismatch())
            }
        }
        #[cfg(feature = "solution-native-baseline")]
        Ok(TypeKind::Builtin(BuiltinType::Bytes)) if value.tag == VJ_VALUE_HEAP_HANDLE => {
            let decoded = state.decode_native_heap_value(value)?;
            if state.native_value_matches_type(&decoded, expected, program.types()) {
                Ok(decoded)
            } else {
                Err(native_task_result_mismatch())
            }
        }
        #[cfg(feature = "solution-native-baseline")]
        Ok(TypeKind::Array(_)) if value.tag == VJ_VALUE_HEAP_HANDLE => {
            let decoded = state.decode_native_heap_value(value)?;
            if native_runtime_value_matches_field_type(state, program, &decoded, expected) {
                Ok(decoded)
            } else {
                Err(native_task_result_mismatch())
            }
        }
        Ok(TypeKind::Optional(_))
            if value == VjValue::null()
                || (value.tag == VJ_VALUE_HEAP_HANDLE
                    && value.auxiliary == 0
                    && value.payload == 0) =>
        {
            Ok(RuntimeValue::Null)
        }
        Ok(TypeKind::Nominal {
            declaration,
            arguments,
        }) if arguments.is_empty() && is_native_unit_enum(program, expected) => value
            .as_integer()
            .and_then(|discriminant| usize::try_from(discriminant).ok())
            .filter(|variant| program.enum_variant_payload_count(*declaration, *variant) == Some(0))
            .map(|variant| RuntimeValue::Enum {
                declaration: *declaration,
                variant,
                payload: std::sync::Arc::from([]),
            })
            .ok_or_else(native_task_result_mismatch),
        #[cfg(feature = "solution-native-baseline")]
        Ok(TypeKind::Optional(inner)) if value.tag == VJ_VALUE_HEAP_HANDLE => {
            let decoded = state.decode_native_heap_value(value)?;
            if native_runtime_value_matches_field_type(state, program, &decoded, *inner) {
                Ok(decoded)
            } else {
                Err(native_task_result_mismatch())
            }
        }
        #[cfg(feature = "solution-native-baseline")]
        Ok(TypeKind::Nominal { .. }) if value.tag == VJ_VALUE_HEAP_HANDLE => {
            let decoded = state.decode_native_heap_value(value)?;
            if native_runtime_value_matches_field_type(state, program, &decoded, expected) {
                Ok(decoded)
            } else {
                Err(native_task_result_mismatch())
            }
        }
        Ok(TypeKind::Task(_)) if value.tag == VJ_VALUE_TASK_HANDLE => {
            decode_native_task_result(program, state, value, expected)
        }
        _ => Err(native_task_result_mismatch()),
    }
}

#[cfg(feature = "solution-native-baseline")]
fn decode_native_task_result(
    program: &TypedCfgProgram<'_>,
    state: &ExecutionState<'_>,
    value: VjValue,
    expected: crate::types::TypeId,
) -> Result<RuntimeValue, RuntimeError> {
    let decoded = RuntimeValue::Task(state.decode_native_task(value)?);
    if state.native_value_matches_type(&decoded, expected, program.types()) {
        Ok(decoded)
    } else {
        Err(native_task_result_mismatch())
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
    parameter_targets: &[Vec<DeclarationId>],
    callable_parameter_inputs_complete: &[bool],
    return_targets: &[DeclarationId],
) -> Result<(), NativeCompileError> {
    let fail = |message: &str| NativeCompileError::new(function.module, None, message.to_owned());
    if function.asynchronous && !allow_void_result {
        return Err(fail(
            "native async functions must enter through the runtime task-creation boundary",
        ));
    }
    if function.asynchronous
        && function
            .result
            .is_some_and(|result| !is_native_task_completion_result(program, result))
    {
        return Err(fail(
            "native async function result type is not supported by the task completion ABI",
        ));
    }
    if !function.captures.is_empty() && function.closure_code.is_none() && !allow_void_result {
        return Err(fail(
            "native non-closure functions cannot declare captured environments",
        ));
    }
    if function.captures.iter().any(|capture| {
        !is_function_type(program, capture.ty) && native_value_tag(program, capture.ty).is_none()
    }) {
        return Err(fail(
            "native closure entries require supported capture types",
        ));
    }
    if function.result.is_some()
        && !is_builtin(program, function.result, BuiltinType::Void)
        && !function.result.is_some_and(|ty| {
            native_value_tag(program, ty).is_some()
                || (is_builtin(program, Some(ty), BuiltinType::Any)
                    && !return_targets.is_empty()
                    && return_targets
                        .iter()
                        .all(|target| find_declaration(program, *target).is_some()))
        })
        && !(allow_void_result && function.result.is_some_and(|ty| is_task_type(program, ty)))
    {
        return Err(fail(&format!(
            "native baseline direct calls require Void or a supported result type; got {:?}",
            function.result.map(|ty| program.types().get(ty))
        )));
    }
    for (index, parameter) in function.parameters.iter().enumerate() {
        if parameter.variadic {
            return Err(fail(
                "native baseline direct calls require non-variadic supported parameter types",
            ));
        }
        if native_value_tag(program, parameter.ty).is_some()
            || is_function_type(program, parameter.ty)
        {
            continue;
        }
        let proven_targets = parameter_targets
            .get(index)
            .map(Vec::as_slice)
            .unwrap_or(&[]);
        let all_inputs_proven_callable = callable_parameter_inputs_complete
            .get(index)
            .copied()
            .unwrap_or(false);
        if !is_builtin(program, Some(parameter.ty), BuiltinType::Any)
            || !native_any_parameter_is_callable(
                program,
                function,
                index,
                proven_targets,
                all_inputs_proven_callable,
            )
        {
            return Err(fail(
                "native baseline direct calls require non-variadic supported parameter types",
            ));
        }
    }
    Ok(())
}

fn native_any_parameter_is_callable(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    parameter_index: usize,
    targets: &[DeclarationId],
    all_inputs_proven_callable: bool,
) -> bool {
    let Some(parameter) = function.parameters.get(parameter_index) else {
        return false;
    };
    if targets.is_empty() || !all_inputs_proven_callable {
        return false;
    }
    let Some(slot) = function.slot_for_binding(parameter.binding) else {
        return false;
    };
    if function.blocks.iter().flat_map(|block| &block.instructions).any(|instruction| {
        matches!(&instruction.kind, CfgInstructionKind::StoreLocal { slot: stored, .. } if *stored == slot)
    }) {
        return false;
    }

    targets
        .iter()
        .all(|target| find_declaration(program, *target).is_some())
}

fn reachable_functions<'a, 'types>(
    program: &'a TypedCfgProgram<'types>,
    entry: &'a TypedCfgFunction,
    functions: &HashMap<DeclarationId, &'a TypedCfgFunction>,
    callable_analysis: &ProgramCallableAnalysis,
) -> Result<Vec<&'a TypedCfgFunction>, NativeCompileError> {
    let mut pending = vec![native_function_identity(entry).ok_or_else(|| {
        NativeCompileError::new(
            entry.module,
            None,
            "native baseline entry must have a named or synthetic function identity".to_owned(),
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

        let function_values = callable_analysis
            .callable_targets
            .get(&declaration)
            .ok_or_else(|| {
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
                        let callable_origin = function
                            .blocks
                            .iter()
                            .flat_map(|block| &block.instructions)
                            .find(|definition| definition.result == Some(*callee))
                            .and_then(|definition| match &definition.kind {
                                CfgInstructionKind::LoadLocal(slot) => {
                                    let parameter = function.parameters.iter().enumerate().find_map(
                                        |(index, parameter)| {
                                            (function.slot_for_binding(parameter.binding)
                                                == Some(*slot))
                                            .then(|| {
                                                let targets = callable_analysis
                                                    .parameter_targets
                                                    .get(&declaration)
                                                    .and_then(|values| values.get(index))
                                                    .map(|values| values.len())
                                                    .unwrap_or(0);
                                                format!(
                                                    "parameter {index}, {targets} proven target(s)"
                                                )
                                            })
                                        },
                                    );
                                    parameter.or_else(|| {
                                        function.captures.iter().enumerate().find_map(
                                            |(index, capture)| {
                                                (function.slot_for_binding(capture.binding)
                                                    == Some(*slot))
                                                .then(|| {
                                                    let targets = callable_analysis
                                                        .function_captures
                                                        .get(&declaration)
                                                        .and_then(|values| values.get(index))
                                                        .map(|values| values.len())
                                                        .unwrap_or(0);
                                                    format!(
                                                        "capture {index}, {targets} proven target(s)"
                                                    )
                                                })
                                            },
                                        )
                                    })
                                }
                                _ => None,
                            })
                            .unwrap_or_else(|| "no direct parameter/capture origin".to_owned());
                        let call_target = function
                            .blocks
                            .iter()
                            .flat_map(|block| &block.instructions)
                            .find(|definition| definition.result == Some(*callee))
                            .map(|definition| match &definition.kind {
                                CfgInstructionKind::StructField { name, .. } => {
                                    format!("field `{name}`")
                                }
                                CfgInstructionKind::Index { .. } => {
                                    "an indexed value (dynamic callable)".to_owned()
                                }
                                CfgInstructionKind::MakeClosure { .. } => {
                                    "a closure value".to_owned()
                                }
                                CfgInstructionKind::LoadLocal(_) => "a local value".to_owned(),
                                CfgInstructionKind::Phi(_) => {
                                    "a merged control-flow value".to_owned()
                                }
                                _ => "a computed value".to_owned(),
                            })
                            .unwrap_or_else(|| "an undefined CFG value".to_owned());
                        let source = program
                            .source_text(function.module, instruction.source)
                            .unwrap_or("<source unavailable>");
                        return Err(NativeCompileError::new(
                            function.module,
                            Some(instruction.source),
                            format!(
                                "native baseline cannot resolve indirect callable targets through {call_target} ({callable_origin}): `{source}`"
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

type AggregateHandlerTargets = HashMap<String, Vec<DeclarationId>>;

#[derive(Clone, Debug, Default)]
struct NativeAggregateInputs {
    functions: Arc<HashMap<DeclarationId, NativeFunctionInputs>>,
}

#[derive(Clone, Debug, Default, Eq, PartialEq)]
struct NativeFunctionInputs {
    parameters: Vec<AggregateHandlerTargets>,
    captures: Vec<AggregateHandlerTargets>,
    function_array_parameters: Vec<Option<Vec<DeclarationId>>>,
    function_captures: Vec<Vec<DeclarationId>>,
    function_parameters: Vec<Vec<DeclarationId>>,
    callable_parameter_inputs_complete: Vec<bool>,
    callable_parameter_inputs_seen: Vec<bool>,
}

struct ProgramCallableAnalysis {
    callable_targets: ProgramFunctionTargets,
    parameter_targets: HashMap<DeclarationId, Vec<Vec<DeclarationId>>>,
    callable_parameter_inputs_complete: HashMap<DeclarationId, Vec<bool>>,
    callable_parameter_inputs_seen: HashMap<DeclarationId, Vec<bool>>,
    return_targets: HashMap<DeclarationId, Vec<DeclarationId>>,
    aggregate_parameters: HashMap<DeclarationId, Vec<AggregateHandlerTargets>>,
    aggregate_captures: HashMap<DeclarationId, Vec<AggregateHandlerTargets>>,
    function_array_parameters: HashMap<DeclarationId, Vec<Option<Vec<DeclarationId>>>>,
    function_captures: HashMap<DeclarationId, Vec<Vec<DeclarationId>>>,
}

struct ResolvedFunctionTargetFacts {
    values: HashMap<CfgValueId, Vec<DeclarationId>>,
    aggregate_values: HashMap<CfgValueId, AggregateHandlerTargets>,
    function_arrays: HashMap<CfgValueId, Vec<DeclarationId>>,
    returned_aggregate: AggregateHandlerTargets,
    returned_callables: Option<Vec<DeclarationId>>,
}

fn resolve_function_target_sets(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    parameter_targets: &[Vec<DeclarationId>],
    parameter_aggregate_targets: &[AggregateHandlerTargets],
    capture_aggregate_targets: &[AggregateHandlerTargets],
    capture_function_targets: &[Vec<DeclarationId>],
    parameter_function_array_targets: &[Option<Vec<DeclarationId>>],
    call_return_aggregate_targets: &HashMap<DeclarationId, AggregateHandlerTargets>,
    call_return_function_targets: &HashMap<DeclarationId, Vec<DeclarationId>>,
    call_return_parameter_indices: &HashMap<DeclarationId, usize>,
) -> ResolvedFunctionTargetFacts {
    let mut values = HashMap::<CfgValueId, Vec<DeclarationId>>::new();
    let mut aggregate_values = HashMap::<CfgValueId, AggregateHandlerTargets>::new();
    let mut function_arrays = HashMap::<CfgValueId, Vec<DeclarationId>>::new();
    let mut local_stores = HashMap::<LocalSlotId, Vec<CfgValueId>>::new();
    let mut local_loads = Vec::new();
    let mut phi_values = Vec::new();
    let mut callable_narrow_values = Vec::new();
    let mut call_values = Vec::<(
        CfgValueId,
        CfgValueId,
        crate::types::TypeId,
        Vec<CfgValueId>,
    )>::new();
    let mut nominal_struct_fields = HashMap::<CfgValueId, HashMap<String, CfgValueId>>::new();
    let mut nominal_struct_field_reads = Vec::<(CfgValueId, CfgValueId, String)>::new();
    let mut nominal_struct_values = HashMap::<CfgValueId, Vec<CfgValueId>>::new();
    let mut nominal_struct_arrays = HashMap::<CfgValueId, Vec<CfgValueId>>::new();
    let mut nominal_struct_array_appends = HashMap::<LocalSlotId, Vec<CfgValueId>>::new();
    let mut struct_array_index_reads = Vec::<(CfgValueId, CfgValueId)>::new();
    let mut function_array_elements = HashMap::<CfgValueId, Vec<CfgValueId>>::new();
    let mut function_array_index_reads = Vec::<(CfgValueId, CfgValueId)>::new();
    let mut function_array_writes = Vec::<(LocalSlotId, CfgValueId)>::new();
    let mut function_array_replacements = Vec::<(CfgValueId, CfgValueId, CfgValueId)>::new();
    let mut array_iteration_sources = Vec::<(LocalSlotId, CfgValueId)>::new();
    let mut struct_field_writes = Vec::<(LocalSlotId, String, CfgValueId)>::new();
    let mut struct_replacements = Vec::<(CfgValueId, CfgValueId, String, CfgValueId)>::new();
    let mut function_array_field_reads = Vec::<(CfgValueId, CfgValueId, String)>::new();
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
                (
                    Some(result),
                    CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                        ModuleBinding::EnumVariant {
                            declaration,
                            variant_index,
                        },
                    )),
                ) if program
                    .enum_variant_payload_count(*declaration, *variant_index)
                    .is_some_and(|count| count > 0) =>
                {
                    // Enum constructors are compile-time call targets, not
                    // runtime functions. An empty target set keeps callable
                    // analysis from treating them as reachable functions.
                    values.insert(result.id, Vec::new());
                }
                (Some(result), CfgInstructionKind::MakeClosure { code, captures })
                    if let Some(declaration) = synthetic_closure_declaration(*code)
                        && native_closure_type_matches(
                            program,
                            result.ty,
                            declaration,
                            captures,
                        ) =>
                {
                    values.insert(result.id, vec![declaration]);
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
                        if function.slot_for_binding(parameter.binding) == Some(*slot)
                            && let Some(targets) = parameter_aggregate_targets.get(index)
                            && !targets.is_empty()
                        {
                            merge_aggregate_handler_targets(
                                &mut aggregate_values,
                                result.id,
                                targets,
                            );
                        }
                    }
                    for (index, capture) in function.captures.iter().enumerate() {
                        if function.slot_for_binding(capture.binding) == Some(*slot)
                            && is_function_type(program, capture.ty)
                            && let Some(targets) = capture_function_targets.get(index)
                            && !targets.is_empty()
                        {
                            values.insert(result.id, targets.clone());
                        }
                        if function.slot_for_binding(capture.binding) == Some(*slot)
                            && let Some(summary) = capture_aggregate_targets.get(index)
                            && !summary.is_empty()
                        {
                            merge_aggregate_handler_targets(
                                &mut aggregate_values,
                                result.id,
                                summary,
                            );
                        }
                    }
                    for (index, parameter) in function.parameters.iter().enumerate() {
                        if function.slot_for_binding(parameter.binding) == Some(*slot)
                            && is_native_function_array(program, parameter.ty)
                            && let Some(Some(targets)) = parameter_function_array_targets.get(index)
                        {
                            function_arrays.insert(result.id, targets.clone());
                        }
                    }
                }
                (Some(result), CfgInstructionKind::Phi(inputs)) => {
                    phi_values.push((result.id, inputs.clone()));
                }
                (Some(result), CfgInstructionKind::CallableNarrow(value)) => {
                    callable_narrow_values.push((result.id, value.id));
                }
                (Some(result), CfgInstructionKind::MakeStruct { fields, .. }) => {
                    nominal_struct_values.insert(result.id, vec![result.id]);
                    nominal_struct_fields.insert(
                        result.id,
                        fields
                            .iter()
                            .map(|(name, _, value)| (name.clone(), value.id))
                            .collect(),
                    );
                }
                (Some(result), CfgInstructionKind::MakeArray(elements)) => {
                    nominal_struct_arrays
                        .insert(result.id, elements.iter().map(|value| value.id).collect());
                    aggregate_values.entry(result.id).or_default();
                    if is_native_function_array(program, result.ty) {
                        function_array_elements
                            .insert(result.id, elements.iter().map(|value| value.id).collect());
                    }
                }
                (Some(result), CfgInstructionKind::Call { callee, arguments }) => {
                    call_values.push((
                        result.id,
                        callee.id,
                        result.ty,
                        arguments.iter().map(|argument| argument.value.id).collect(),
                    ));
                }
                (
                    Some(result),
                    CfgInstructionKind::StructReplace {
                        receiver,
                        name,
                        value,
                        ..
                    },
                ) => {
                    struct_replacements.push((result.id, receiver.id, name.clone(), value.id));
                    aggregate_values.entry(result.id).or_default();
                }
                (Some(result), CfgInstructionKind::Index { receiver, .. }) => {
                    struct_array_index_reads.push((result.id, receiver.id));
                    if is_native_function_array(program, receiver.ty) {
                        function_array_index_reads.push((result.id, receiver.id));
                    }
                }
                (
                    Some(result),
                    CfgInstructionKind::ArrayReplace {
                        receiver, value, ..
                    },
                ) if is_native_function_array(program, receiver.ty) => {
                    function_array_replacements.push((result.id, receiver.id, value.id));
                    function_arrays.entry(result.id).or_default();
                }
                (Some(result), CfgInstructionKind::StructField { receiver, name, .. }) => {
                    nominal_struct_field_reads.push((result.id, receiver.id, name.clone()));
                    if is_native_function_array(program, result.ty) {
                        function_array_field_reads.push((result.id, receiver.id, name.clone()));
                    }
                }
                _ => {}
            }
            if let CfgInstructionKind::StoreLocal { slot, value } = &instruction.kind {
                local_stores.entry(*slot).or_default().push(value.id);
            }
            if let CfgInstructionKind::ArrayAppend { slot, value } = &instruction.kind {
                nominal_struct_array_appends
                    .entry(*slot)
                    .or_default()
                    .push(value.id);
            }
            if let CfgInstructionKind::StructSet {
                slot, name, value, ..
            } = &instruction.kind
            {
                struct_field_writes.push((*slot, name.clone(), value.id));
            }
            if let CfgInstructionKind::ArraySet { slot, value, .. } = &instruction.kind
                && function
                    .locals
                    .iter()
                    .any(|local| local.slot == *slot && is_native_function_array(program, local.ty))
            {
                function_array_writes.push((*slot, value.id));
            }
        }
        if let CfgTerminator::ForEachArray { iterable, slot, .. } = &block.terminator {
            array_iteration_sources.push((*slot, iterable.id));
        }
    }
    let return_values = function
        .blocks
        .iter()
        .filter_map(|block| match &block.terminator {
            CfgTerminator::Return(Some(value)) => Some(value.id),
            _ => None,
        })
        .collect::<Vec<_>>();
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
        for (result, source) in &callable_narrow_values {
            if let Some(targets) = values.get(source).cloned() {
                changed |= merge_function_targets(&mut values, *result, targets);
            }
        }
        for (result, slot) in &local_loads {
            if function
                .locals
                .iter()
                .any(|local| local.slot == *slot && is_native_function_array(program, local.ty))
            {
                for (write_slot, value) in &function_array_writes {
                    if write_slot != slot {
                        continue;
                    }
                    let Some(targets) = values.get(value).cloned() else {
                        continue;
                    };
                    changed |=
                        merge_function_targets(&mut function_arrays, *result, targets.clone());
                    if let Some(stores) = local_stores.get(slot) {
                        for source in stores {
                            changed |= merge_function_targets(
                                &mut function_arrays,
                                *source,
                                targets.clone(),
                            );
                        }
                    }
                }
            }
            for (write_slot, field_name, field_value) in &struct_field_writes {
                if write_slot != slot {
                    continue;
                }
                let mut field_summary = AggregateHandlerTargets::new();
                if let Some(targets) = values.get(field_value) {
                    merge_aggregate_target_set(&mut field_summary, field_name.clone(), targets);
                }
                if let Some(nested) = aggregate_values.get(field_value) {
                    merge_aggregate_field_maps(
                        &mut field_summary,
                        nested,
                        Some(field_name.as_str()),
                    );
                }
                changed |=
                    merge_aggregate_handler_targets(&mut aggregate_values, *result, &field_summary);
                if let Some(stores) = local_stores.get(slot) {
                    for source in stores {
                        changed |= merge_aggregate_handler_targets(
                            &mut aggregate_values,
                            *source,
                            &field_summary,
                        );
                    }
                }
            }
            let Some(stores) = local_stores.get(slot) else {
                for (iteration_slot, iterable) in &array_iteration_sources {
                    if iteration_slot == slot
                        && let Some(summary) = aggregate_values.get(iterable).cloned()
                    {
                        changed |= merge_aggregate_handler_targets(
                            &mut aggregate_values,
                            *result,
                            &summary,
                        );
                    }
                }
                continue;
            };
            if stores.is_empty() {
                continue;
            }
            let unresolved = stores
                .iter()
                .filter(|source| !values.contains_key(source))
                .copied()
                .collect::<Vec<_>>();
            let unresolved_are_identity_calls = unresolved.iter().all(|source| {
                call_values
                    .iter()
                    .find(|(call_result, _, _, _)| call_result == source)
                    .is_some_and(|(_, callee, _, arguments)| {
                        values.get(callee).is_some_and(|targets| {
                            !targets.is_empty()
                                && targets.iter().all(|target| {
                                    call_return_parameter_indices
                                        .get(target)
                                        .is_some_and(|index| arguments.get(*index) == Some(result))
                                })
                        })
                    })
            });
            if unresolved.is_empty() || unresolved_are_identity_calls {
                let candidates = stores
                    .iter()
                    .filter_map(|source| values.get(source))
                    .flat_map(|targets| targets.iter().copied())
                    .collect::<Vec<_>>();
                changed |= merge_function_targets(&mut values, *result, candidates);
            }
            if stores.iter().all(|source| {
                nominal_struct_values.contains_key(source)
                    || struct_replacements
                        .iter()
                        .any(|(replacement, receiver, _, _)| {
                            replacement == source && receiver == result
                        })
            }) {
                let candidates = stores
                    .iter()
                    .filter_map(|source| nominal_struct_values.get(source))
                    .flat_map(|sources| sources.iter().copied())
                    .collect::<Vec<_>>();
                changed |= merge_cfg_value_ids(&mut nominal_struct_values, *result, candidates);
            }
            if stores
                .iter()
                .all(|source| nominal_struct_arrays.contains_key(source))
            {
                let mut candidates = stores
                    .iter()
                    .flat_map(|source| nominal_struct_arrays[source].iter().copied())
                    .collect::<Vec<_>>();
                if let Some(appends) = nominal_struct_array_appends.get(slot) {
                    candidates.extend(appends.iter().copied());
                }
                changed |= merge_cfg_value_ids(&mut nominal_struct_arrays, *result, candidates);
            }
            if stores
                .iter()
                .all(|source| aggregate_values.contains_key(source))
            {
                let mut summary = AggregateHandlerTargets::new();
                for source in stores {
                    if let Some(source_summary) = aggregate_values.get(source) {
                        merge_aggregate_field_maps(&mut summary, source_summary, None);
                    }
                }
                if let Some(appends) = nominal_struct_array_appends.get(slot) {
                    if appends
                        .iter()
                        .any(|source| !aggregate_values.contains_key(source))
                    {
                        continue;
                    }
                    for source in appends {
                        if let Some(source_summary) = aggregate_values.get(source) {
                            merge_aggregate_field_maps(&mut summary, source_summary, None);
                        }
                    }
                }
                changed |=
                    merge_aggregate_handler_targets(&mut aggregate_values, *result, &summary);
            }
            if stores
                .iter()
                .all(|source| function_arrays.contains_key(source))
                && nominal_struct_array_appends
                    .get(slot)
                    .is_none_or(Vec::is_empty)
            {
                let candidates = stores
                    .iter()
                    .flat_map(|source| function_arrays[source].iter().copied())
                    .collect::<Vec<_>>();
                changed |= merge_function_targets(&mut function_arrays, *result, candidates);
            }
            for (iteration_slot, iterable) in &array_iteration_sources {
                if iteration_slot == slot
                    && let Some(summary) = aggregate_values.get(iterable).cloned()
                {
                    changed |=
                        merge_aggregate_handler_targets(&mut aggregate_values, *result, &summary);
                }
            }
        }
        for (struct_value, fields) in &nominal_struct_fields {
            let mut summary = AggregateHandlerTargets::new();
            for (name, field_value) in fields {
                if let Some(targets) = values.get(field_value) {
                    merge_aggregate_target_set(&mut summary, name.clone(), targets);
                }
                if let Some(field_summary) = aggregate_values.get(field_value) {
                    merge_aggregate_field_maps(&mut summary, field_summary, Some(name.as_str()));
                }
            }
            changed |=
                merge_aggregate_handler_targets(&mut aggregate_values, *struct_value, &summary);
        }
        for (array_value, elements) in &nominal_struct_arrays {
            let mut summary = AggregateHandlerTargets::new();
            for element in elements {
                if let Some(element_summary) = aggregate_values.get(element) {
                    merge_aggregate_field_maps(&mut summary, element_summary, None);
                }
            }
            changed |=
                merge_aggregate_handler_targets(&mut aggregate_values, *array_value, &summary);
        }
        for (array_value, elements) in &function_array_elements {
            if elements.iter().all(|element| values.contains_key(element)) {
                let targets = elements
                    .iter()
                    .flat_map(|element| values[element].iter().copied())
                    .collect::<Vec<_>>();
                changed |= merge_function_targets(&mut function_arrays, *array_value, targets);
            }
        }
        for (result, receiver, field_name, field_value) in &struct_replacements {
            if let Some(sources) = nominal_struct_values.get(receiver).cloned()
                && !sources.is_empty()
                && sources
                    .iter()
                    .all(|source| nominal_struct_fields.contains_key(source))
            {
                let mut source_fields = sources
                    .iter()
                    .map(|source| nominal_struct_fields[source].clone());
                if let Some(mut fields) = source_fields.next()
                    && source_fields.all(|other| other == fields)
                {
                    fields.insert(field_name.clone(), *field_value);
                    nominal_struct_fields.insert(*result, fields);
                    changed |=
                        merge_cfg_value_ids(&mut nominal_struct_values, *result, vec![*result]);
                }
            }
            let Some(receiver_summary) = aggregate_values.get(receiver) else {
                continue;
            };
            let mut replacement_summary = receiver_summary.clone();
            let nested_prefix = format!("{field_name}.");
            replacement_summary
                .retain(|path, _| path != field_name && !path.starts_with(&nested_prefix));
            if let Some(targets) = values.get(field_value) {
                merge_aggregate_target_set(&mut replacement_summary, field_name.clone(), targets);
            }
            if let Some(nested) = aggregate_values.get(field_value) {
                merge_aggregate_field_maps(
                    &mut replacement_summary,
                    nested,
                    Some(field_name.as_str()),
                );
            }
            changed |= merge_aggregate_handler_targets(
                &mut aggregate_values,
                *result,
                &replacement_summary,
            );
        }
        for (result, receiver, value) in &function_array_replacements {
            let Some(mut targets) = function_arrays.get(receiver).cloned() else {
                continue;
            };
            let Some(replacement_targets) = values.get(value) else {
                continue;
            };
            targets.extend(replacement_targets.iter().copied());
            changed |= merge_function_targets(&mut function_arrays, *result, targets);
        }
        for (result, receiver, field_name) in &function_array_field_reads {
            let Some(sources) = nominal_struct_values.get(receiver) else {
                continue;
            };
            if sources.is_empty()
                || sources
                    .iter()
                    .any(|source| !nominal_struct_fields.contains_key(source))
            {
                continue;
            }
            let Some(field_values) = sources
                .iter()
                .map(|source| nominal_struct_fields[source].get(field_name).copied())
                .collect::<Option<Vec<_>>>()
            else {
                continue;
            };
            if field_values
                .iter()
                .any(|field_value| !function_arrays.contains_key(field_value))
            {
                continue;
            }
            let targets = field_values
                .iter()
                .flat_map(|field_value| function_arrays[field_value].iter().copied())
                .collect::<Vec<_>>();
            changed |= merge_function_targets(&mut function_arrays, *result, targets);
        }
        for (result, receiver) in &function_array_index_reads {
            if let Some(targets) = function_arrays.get(receiver).cloned() {
                changed |= merge_function_targets(&mut values, *result, targets);
            }
        }
        for (result, receiver) in &struct_array_index_reads {
            if let Some(elements) = nominal_struct_arrays.get(receiver) {
                changed |=
                    merge_cfg_value_ids(&mut nominal_struct_values, *result, elements.clone());
                if let Some(summary) = aggregate_values.get(receiver).cloned() {
                    changed |=
                        merge_aggregate_handler_targets(&mut aggregate_values, *result, &summary);
                }
                continue;
            }
            if let Some(summary) = aggregate_values.get(receiver).cloned() {
                changed |=
                    merge_aggregate_handler_targets(&mut aggregate_values, *result, &summary);
            }
            let Some((_, slot)) = local_loads
                .iter()
                .find(|(loaded_value, _)| loaded_value == receiver)
            else {
                continue;
            };
            let Some(stores) = local_stores.get(slot) else {
                continue;
            };
            if stores.is_empty()
                || stores
                    .iter()
                    .any(|source| !nominal_struct_arrays.contains_key(source))
            {
                continue;
            }
            let mut candidates = stores
                .iter()
                .flat_map(|source| nominal_struct_arrays[source].iter().copied())
                .collect::<Vec<_>>();
            if let Some(appends) = nominal_struct_array_appends.get(slot) {
                candidates.extend(appends.iter().copied());
            }
            changed |= merge_cfg_value_ids(&mut nominal_struct_values, *result, candidates);
            if let Some(summary) = aggregate_values.get(receiver).cloned() {
                changed |=
                    merge_aggregate_handler_targets(&mut aggregate_values, *result, &summary);
            }
        }
        for (result, receiver, field_name) in &nominal_struct_field_reads {
            if let Some(summary) = aggregate_values.get(receiver) {
                if let Some(targets) = summary.get(field_name) {
                    changed |= merge_function_targets(&mut values, *result, targets.clone());
                }
                let nested_prefix = format!("{field_name}.");
                let nested = summary
                    .iter()
                    .filter_map(|(path, targets)| {
                        path.strip_prefix(&nested_prefix)
                            .map(|suffix| (suffix.to_owned(), targets.clone()))
                    })
                    .collect::<AggregateHandlerTargets>();
                changed |= merge_aggregate_handler_targets(&mut aggregate_values, *result, &nested);
            }
            let Some(sources) = nominal_struct_values.get(receiver) else {
                continue;
            };
            if sources.is_empty()
                || sources
                    .iter()
                    .any(|source| !nominal_struct_fields.contains_key(source))
            {
                continue;
            }
            let Some(field_values) = sources
                .iter()
                .map(|source| nominal_struct_fields[source].get(field_name).copied())
                .collect::<Option<Vec<_>>>()
            else {
                continue;
            };
            if field_values
                .iter()
                .any(|field_value| !values.contains_key(field_value))
            {
                continue;
            }
            let candidates = field_values
                .iter()
                .flat_map(|field_value| values[field_value].iter().copied())
                .collect::<Vec<_>>();
            changed |= merge_function_targets(&mut values, *result, candidates);
        }
        for (result, callee, result_type, arguments) in &call_values {
            let Some(targets) = values.get(callee).cloned() else {
                continue;
            };
            if targets.is_empty() && !values.contains_key(result) {
                values.insert(*result, Vec::new());
                changed = true;
            }
            if (is_function_type(program, *result_type)
                || is_builtin(program, Some(*result_type), BuiltinType::Any))
                && targets.iter().all(|target| {
                    if let Some(index) = call_return_parameter_indices.get(target) {
                        arguments
                            .get(*index)
                            .is_some_and(|argument| values.contains_key(argument))
                    } else {
                        call_return_function_targets
                            .get(target)
                            .is_some_and(|returned| !returned.is_empty())
                    }
                })
            {
                let mut callable_targets = Vec::new();
                for target in &targets {
                    if let Some(indices) = call_return_parameter_indices.get(target) {
                        if let Some(argument) = arguments.get(*indices)
                            && let Some(returned) = values.get(argument)
                        {
                            callable_targets.extend(returned.iter().copied());
                        }
                    } else if let Some(returned) = call_return_function_targets.get(target) {
                        callable_targets.extend(returned.iter().copied());
                    }
                }
                changed |= merge_function_targets(&mut values, *result, callable_targets);
            }
            let mut summary = AggregateHandlerTargets::new();
            for target in &targets {
                if let Some(target_summary) = call_return_aggregate_targets.get(target) {
                    merge_aggregate_field_maps(&mut summary, target_summary, None);
                }
            }
            changed |= merge_aggregate_handler_targets(&mut aggregate_values, *result, &summary);
        }
        if !changed {
            break;
        }
    }
    for targets in values.values_mut() {
        targets.sort_by_key(|declaration| (declaration.module.index(), declaration.item_index));
        targets.dedup();
    }
    let mut returned_aggregate = AggregateHandlerTargets::new();
    for value in &return_values {
        if let Some(summary) = aggregate_values.get(value) {
            merge_aggregate_field_maps(&mut returned_aggregate, summary, None);
        }
    }
    let returned_callables = if function.result.is_some_and(|result| {
        is_function_type(program, result) || is_builtin(program, Some(result), BuiltinType::Any)
    }) && !return_values.is_empty()
        && return_values.iter().all(|value| values.contains_key(value))
    {
        Some(
            return_values
                .iter()
                .flat_map(|value| values[value].iter().copied())
                .collect(),
        )
    } else {
        None
    };
    ResolvedFunctionTargetFacts {
        values,
        aggregate_values,
        function_arrays,
        returned_aggregate,
        returned_callables,
    }
}

type ProgramFunctionTargets = HashMap<DeclarationId, HashMap<CfgValueId, Vec<DeclarationId>>>;

fn callable_return_parameter_indices(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
) -> Option<usize> {
    if !function.result.is_some_and(|result| {
        is_function_type(program, result) || is_builtin(program, Some(result), BuiltinType::Any)
    }) {
        return None;
    }
    let mut returned = Vec::new();
    let mut has_return = false;
    for block in &function.blocks {
        let CfgTerminator::Return(Some(value)) = &block.terminator else {
            continue;
        };
        has_return = true;
        let definition = function
            .blocks
            .iter()
            .flat_map(|block| &block.instructions)
            .find(|instruction| {
                instruction
                    .result
                    .is_some_and(|result| result.id == value.id)
            })?;
        let CfgInstructionKind::LoadLocal(slot) = &definition.kind else {
            return None;
        };
        let (index, parameter) = function
            .parameters
            .iter()
            .enumerate()
            .find(|(_, parameter)| function.slot_for_binding(parameter.binding) == Some(*slot))?;
        if parameter.ty != value.ty
            || !(is_function_type(program, parameter.ty)
                || is_builtin(program, Some(parameter.ty), BuiltinType::Any))
        {
            return None;
        }
        if function.blocks.iter().flat_map(|block| &block.instructions).any(|instruction| {
            matches!(&instruction.kind, CfgInstructionKind::StoreLocal { slot: stored, .. } if *stored == *slot)
        }) {
            return None;
        }
        if returned.first().is_some_and(|previous| *previous != index) {
            return None;
        }
        returned.push(index);
    }
    has_return.then(|| returned[0])
}

fn resolve_program_function_targets(
    program: &TypedCfgProgram<'_>,
    functions: &HashMap<DeclarationId, &TypedCfgFunction>,
    root: DeclarationId,
    root_aggregate_inputs: &NativeAggregateInputs,
) -> ProgramCallableAnalysis {
    let mut parameter_targets = functions
        .iter()
        .map(|(declaration, function)| {
            (
                *declaration,
                vec![Vec::<DeclarationId>::new(); function.parameters.len()],
            )
        })
        .collect::<HashMap<_, _>>();
    let mut parameter_aggregate_targets = functions
        .iter()
        .map(|(declaration, function)| {
            (
                *declaration,
                vec![AggregateHandlerTargets::new(); function.parameters.len()],
            )
        })
        .collect::<HashMap<_, _>>();
    let mut capture_aggregate_targets = functions
        .iter()
        .map(|(declaration, function)| {
            (
                *declaration,
                vec![AggregateHandlerTargets::new(); function.captures.len()],
            )
        })
        .collect::<HashMap<_, _>>();
    let mut capture_function_targets = functions
        .iter()
        .map(|(declaration, function)| {
            (
                *declaration,
                vec![Vec::<DeclarationId>::new(); function.captures.len()],
            )
        })
        .collect::<HashMap<_, _>>();
    let mut parameter_function_array_targets: HashMap<
        DeclarationId,
        Vec<Option<Vec<DeclarationId>>>,
    > = functions
        .iter()
        .map(|(declaration, function)| (*declaration, vec![None; function.parameters.len()]))
        .collect::<HashMap<_, _>>();
    for (declaration, inputs) in root_aggregate_inputs.functions.iter() {
        if let Some(parameters) = parameter_aggregate_targets.get_mut(declaration) {
            for (parameter, input) in parameters.iter_mut().zip(&inputs.parameters) {
                merge_aggregate_field_maps(parameter, input, None);
            }
        }
        if let Some(captures) = capture_aggregate_targets.get_mut(declaration) {
            for (capture, input) in captures.iter_mut().zip(&inputs.captures) {
                merge_aggregate_field_maps(capture, input, None);
            }
        }
        if let Some(captures) = capture_function_targets.get_mut(declaration) {
            for (capture, input) in captures.iter_mut().zip(&inputs.function_captures) {
                for target in input {
                    if !capture.contains(target) {
                        capture.push(*target);
                    }
                }
            }
        }
        if let Some(parameters) = parameter_targets.get_mut(declaration) {
            for (parameter, input) in parameters.iter_mut().zip(&inputs.function_parameters) {
                for target in input {
                    if !parameter.contains(target) {
                        parameter.push(*target);
                    }
                }
            }
        }
        if let Some(arrays) = parameter_function_array_targets.get_mut(declaration) {
            for (array, input) in arrays.iter_mut().zip(&inputs.function_array_parameters) {
                if let (Some(targets), Some(input)) = (array, input) {
                    for target in input {
                        if !targets.contains(target) {
                            targets.push(*target);
                        }
                    }
                }
            }
        }
    }
    let mut return_aggregate_targets = HashMap::<DeclarationId, AggregateHandlerTargets>::new();
    let mut return_function_targets = HashMap::<DeclarationId, Vec<DeclarationId>>::new();
    let return_parameter_indices = functions
        .iter()
        .filter_map(|(declaration, function)| {
            callable_return_parameter_indices(program, function)
                .map(|indices| (*declaration, indices))
        })
        .collect::<HashMap<_, _>>();

    let mut reachable = std::collections::HashSet::from([root]);
    loop {
        let function_facts = reachable
            .iter()
            .filter_map(|declaration| {
                let function = functions.get(declaration)?;
                let parameters = &parameter_targets[declaration];
                let aggregate_parameters = &parameter_aggregate_targets[declaration];
                let aggregate_captures = &capture_aggregate_targets[declaration];
                let function_captures = &capture_function_targets[declaration];
                let function_array_parameters = &parameter_function_array_targets[declaration];
                Some((
                    *declaration,
                    resolve_function_target_sets(
                        program,
                        function,
                        parameters,
                        aggregate_parameters,
                        aggregate_captures,
                        function_captures,
                        function_array_parameters,
                        &return_aggregate_targets,
                        &return_function_targets,
                        &return_parameter_indices,
                    ),
                ))
            })
            .collect::<HashMap<_, _>>();
        let values = function_facts
            .iter()
            .map(|(declaration, facts)| (*declaration, facts.values.clone()))
            .collect::<ProgramFunctionTargets>();
        let mut changed = false;
        for (declaration, facts) in &function_facts {
            if let Some(returned_targets) = &facts.returned_callables {
                let targets = return_function_targets.entry(*declaration).or_default();
                for target in returned_targets {
                    if !targets.contains(target) {
                        targets.push(*target);
                        changed = true;
                    }
                }
            }
        }
        let mut discovered = Vec::new();
        let mut parameter_input_seen = functions
            .iter()
            .map(|(declaration, function)| (*declaration, vec![false; function.parameters.len()]))
            .collect::<HashMap<_, _>>();
        let mut parameter_input_complete = functions
            .iter()
            .map(|(declaration, function)| (*declaration, vec![true; function.parameters.len()]))
            .collect::<HashMap<_, _>>();
        for (declaration, inputs) in root_aggregate_inputs.functions.iter() {
            if let (Some(seen), Some(complete)) = (
                parameter_input_seen.get_mut(declaration),
                parameter_input_complete.get_mut(declaration),
            ) {
                for (((seen, complete), input_seen), input_complete) in seen
                    .iter_mut()
                    .zip(complete.iter_mut())
                    .zip(&inputs.callable_parameter_inputs_seen)
                    .zip(&inputs.callable_parameter_inputs_complete)
                {
                    if *input_seen {
                        *seen = true;
                        *complete &= *input_complete;
                    }
                }
            }
        }

        for caller_id in &reachable {
            let Some(caller) = functions.get(caller_id) else {
                continue;
            };
            let caller_facts = &function_facts[caller_id];
            let caller_values = &caller_facts.values;
            for block in &caller.blocks {
                for instruction in &block.instructions {
                    if let CfgInstructionKind::MakeClosure { code, captures } = &instruction.kind
                        && let Some(target_id) = synthetic_closure_declaration(*code)
                        && let Some(target) = functions.get(&target_id)
                        && target.captures.len() == captures.len()
                    {
                        discovered.push(target_id);
                        if let Some(target_captures) = capture_aggregate_targets.get_mut(&target_id)
                        {
                            for (index, capture) in captures.iter().enumerate() {
                                if is_function_type(program, capture.ty) {
                                    continue;
                                }
                                for value in
                                    caller
                                        .blocks
                                        .iter()
                                        .flat_map(|block| &block.instructions)
                                        .filter_map(|definition| {
                                            match (&definition.result, &definition.kind) {
                                                (
                                                    Some(result),
                                                    CfgInstructionKind::LoadLocal(slot),
                                                ) if *slot == capture.slot => Some(result.id),
                                                (
                                                    _,
                                                    CfgInstructionKind::StoreLocal { slot, value },
                                                ) if *slot == capture.slot => Some(value.id),
                                                _ => None,
                                            }
                                        })
                                {
                                    if let Some(summary) = caller_facts.aggregate_values.get(&value)
                                    {
                                        changed |= merge_aggregate_field_maps(
                                            &mut target_captures[index],
                                            summary,
                                            None,
                                        );
                                    }
                                }
                            }
                        }
                        for (index, capture) in captures.iter().enumerate() {
                            if !is_function_type(program, capture.ty) {
                                continue;
                            }
                            let mut candidates = Vec::new();
                            for (parameter_index, parameter) in caller.parameters.iter().enumerate()
                            {
                                if caller.slot_for_binding(parameter.binding) == Some(capture.slot)
                                    && let Some(targets) = parameter_targets
                                        .get(caller_id)
                                        .and_then(|parameters| parameters.get(parameter_index))
                                {
                                    candidates.extend(targets.iter().copied());
                                }
                            }
                            for (capture_index, caller_capture) in
                                caller.captures.iter().enumerate()
                            {
                                if caller.slot_for_binding(caller_capture.binding)
                                    == Some(capture.slot)
                                    && let Some(targets) = capture_function_targets
                                        .get(caller_id)
                                        .and_then(|captures| captures.get(capture_index))
                                {
                                    candidates.extend(targets.iter().copied());
                                }
                            }
                            for value in caller
                                .blocks
                                .iter()
                                .flat_map(|block| &block.instructions)
                                .filter_map(|definition| {
                                    match (&definition.result, &definition.kind) {
                                        (Some(result), CfgInstructionKind::LoadLocal(slot))
                                            if *slot == capture.slot =>
                                        {
                                            Some(result.id)
                                        }
                                        (_, CfgInstructionKind::StoreLocal { slot, value })
                                            if *slot == capture.slot =>
                                        {
                                            Some(value.id)
                                        }
                                        _ => None,
                                    }
                                })
                            {
                                if let Some(targets) = caller_facts.values.get(&value) {
                                    candidates.extend(targets.iter().copied());
                                }
                            }
                            candidates
                                .sort_by_key(|target| (target.module.index(), target.item_index));
                            candidates.dedup();
                            if let Some(target_captures) =
                                capture_function_targets.get_mut(&target_id)
                                && let Some(targets) = target_captures.get_mut(index)
                            {
                                for target in candidates {
                                    if !targets.contains(&target) {
                                        targets.push(target);
                                        changed = true;
                                    }
                                }
                            }
                        }
                    }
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
                        if target.parameters.len() != arguments.len() {
                            continue;
                        }
                        discovered.push(*target_id);
                        let Some(target_parameters) = parameter_targets.get_mut(target_id) else {
                            continue;
                        };
                        for (index, argument) in arguments.iter().enumerate() {
                            if is_builtin(
                                program,
                                Some(target.parameters[index].ty),
                                BuiltinType::Any,
                            ) {
                                parameter_input_seen
                                    .get_mut(target_id)
                                    .expect("call target has input tracking")[index] = true;
                                if caller_values
                                    .get(&argument.value.id)
                                    .is_none_or(Vec::is_empty)
                                {
                                    parameter_input_complete
                                        .get_mut(target_id)
                                        .expect("call target has input tracking")[index] = false;
                                }
                            }
                            if is_native_function_array(program, target.parameters[index].ty) {
                                if let Some(argument_targets) =
                                    caller_facts.function_arrays.get(&argument.value.id)
                                    && let Some(parameters) =
                                        parameter_function_array_targets.get_mut(target_id)
                                    && let Some(parameter) = parameters.get_mut(index)
                                {
                                    match parameter {
                                        Some(existing) => {
                                            for candidate in argument_targets {
                                                if !existing.contains(candidate) {
                                                    existing.push(*candidate);
                                                    changed = true;
                                                }
                                            }
                                        }
                                        None => {
                                            *parameter = Some(argument_targets.clone());
                                            changed = true;
                                        }
                                    }
                                }
                            } else if !is_function_type(program, target.parameters[index].ty)
                                && !is_builtin(
                                    program,
                                    Some(target.parameters[index].ty),
                                    BuiltinType::Any,
                                )
                            {
                                if let Some(argument_summary) =
                                    caller_facts.aggregate_values.get(&argument.value.id)
                                    && let Some(target_aggregate_parameters) =
                                        parameter_aggregate_targets.get_mut(target_id)
                                {
                                    changed |= merge_aggregate_field_maps(
                                        &mut target_aggregate_parameters[index],
                                        argument_summary,
                                        None,
                                    );
                                }
                            } else if let Some(argument_targets) =
                                caller_values.get(&argument.value.id)
                            {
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
        }
        for (declaration, facts) in &function_facts {
            changed |= merge_aggregate_field_maps(
                return_aggregate_targets.entry(*declaration).or_default(),
                &facts.returned_aggregate,
                None,
            );
        }
        for declaration in discovered {
            changed |= reachable.insert(declaration);
        }
        let callable_parameter_inputs_seen = parameter_input_seen.clone();
        let callable_parameter_inputs_complete = functions
            .iter()
            .map(|(declaration, function)| {
                let values = function
                    .parameters
                    .iter()
                    .enumerate()
                    .map(|(index, parameter)| {
                        is_builtin(program, Some(parameter.ty), BuiltinType::Any)
                            && parameter_input_seen[declaration][index]
                            && parameter_input_complete[declaration][index]
                            && parameter_targets[declaration][index].len() > 0
                    })
                    .collect();
                (*declaration, values)
            })
            .collect();
        if !changed {
            return ProgramCallableAnalysis {
                callable_targets: values,
                parameter_targets,
                callable_parameter_inputs_complete,
                callable_parameter_inputs_seen,
                return_targets: return_function_targets,
                aggregate_parameters: parameter_aggregate_targets,
                aggregate_captures: capture_aggregate_targets,
                function_array_parameters: parameter_function_array_targets,
                function_captures: capture_function_targets,
            };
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

fn merge_cfg_value_ids(
    values: &mut HashMap<CfgValueId, Vec<CfgValueId>>,
    result: CfgValueId,
    candidates: Vec<CfgValueId>,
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

fn merge_aggregate_target_set(
    aggregate: &mut AggregateHandlerTargets,
    field: String,
    candidates: &[DeclarationId],
) -> bool {
    let targets = aggregate.entry(field).or_default();
    let mut changed = false;
    for candidate in candidates {
        if !targets.contains(candidate) {
            targets.push(*candidate);
            changed = true;
        }
    }
    changed
}

fn merge_aggregate_field_maps(
    aggregate: &mut AggregateHandlerTargets,
    source: &AggregateHandlerTargets,
    prefix: Option<&str>,
) -> bool {
    let mut changed = false;
    for (field, targets) in source {
        let field = prefix.map_or_else(|| field.clone(), |prefix| format!("{prefix}.{field}"));
        changed |= merge_aggregate_target_set(aggregate, field, targets);
    }
    changed
}

fn merge_aggregate_handler_targets(
    values: &mut HashMap<CfgValueId, AggregateHandlerTargets>,
    result: CfgValueId,
    candidates: &AggregateHandlerTargets,
) -> bool {
    merge_aggregate_field_maps(values.entry(result).or_default(), candidates, None)
}

#[cfg(feature = "solution-native-baseline")]
fn collect_async_dependencies(
    program: &TypedCfgProgram<'_>,
    functions: &[&TypedCfgFunction],
    callable_facts: &ProgramFunctionTargets,
    native_activation_declarations: &HashSet<DeclarationId>,
) -> Vec<DeclarationId> {
    let mut dependencies = std::collections::HashSet::new();
    dependencies.extend(native_activation_declarations.iter().copied());
    for function in functions {
        let Some(declaration) = native_function_identity(function) else {
            continue;
        };
        let Some(declarations) = callable_facts.get(&declaration) else {
            continue;
        };
        for block in &function.blocks {
            for instruction in &block.instructions {
                let CfgInstructionKind::Call { callee, arguments } = &instruction.kind else {
                    continue;
                };
                if let Some(targets) = declarations.get(&callee.id) {
                    dependencies.extend(
                        targets
                            .iter()
                            .copied()
                            .filter(|target| native_activation_declarations.contains(target)),
                    );
                    continue;
                }
                let Some(ResolvedValue::Module(ModuleBinding::HostFunction(host_function))) =
                    function
                        .blocks
                        .iter()
                        .flat_map(|block| &block.instructions)
                        .find(|definition| {
                            definition.result.is_some_and(|value| value.id == callee.id)
                        })
                        .and_then(|definition| match &definition.kind {
                            CfgInstructionKind::LoadResolved(resolved) => Some(resolved),
                            _ => None,
                        })
                else {
                    continue;
                };
                let Some(host_module) = program
                    .host_modules
                    .get(host_function.module().index())
                    .filter(|module| module.id == host_function.module())
                else {
                    continue;
                };
                let is_http_server_callback = host_module.spec.key.name == "intrinsic.http"
                    && host_module
                        .spec
                        .functions
                        .get(host_function.ordinal())
                        .is_some_and(|host_function| host_function.name == "serveHttp");
                if is_http_server_callback
                    && let Some(callback_argument) = arguments.get(1)
                    && let Some(targets) = declarations.get(&callback_argument.value.id)
                {
                    dependencies.extend(targets.iter().copied());
                }
            }
        }
    }
    let mut dependencies = dependencies.into_iter().collect::<Vec<_>>();
    dependencies.sort_by_key(|declaration| (declaration.module.index(), declaration.item_index));
    dependencies
}

#[cfg(feature = "solution-native-baseline")]
fn collect_native_activation_declarations(
    _program: &TypedCfgProgram<'_>,
    functions: &[&TypedCfgFunction],
    callable_facts: &ProgramFunctionTargets,
) -> HashSet<DeclarationId> {
    let mut declarations = functions
        .iter()
        .filter(|function| function.asynchronous)
        .filter_map(|function| native_function_identity(function))
        .collect::<HashSet<_>>();
    for function in functions {
        let Some(declaration) = native_function_identity(function) else {
            continue;
        };
        let Some(targets_by_value) = callable_facts.get(&declaration) else {
            continue;
        };
        for instruction in function.blocks.iter().flat_map(|block| &block.instructions) {
            let CfgInstructionKind::Call { callee, .. } = &instruction.kind else {
                continue;
            };
            if let Some(targets) = targets_by_value.get(&callee.id) {
                declarations.extend(targets.iter().copied().filter(|target| {
                    find_declaration(_program, *target)
                        .is_some_and(|function| function.asynchronous)
                }));
            }
        }
    }
    loop {
        let mut changed = false;
        for function in functions.iter().filter(|function| !function.asynchronous) {
            let Some(declaration) = native_function_identity(function) else {
                continue;
            };
            if declarations.contains(&declaration) {
                continue;
            }
            let has_activation_call =
                callable_facts
                    .get(&declaration)
                    .is_some_and(|targets_by_value| {
                        function.blocks.iter().any(|block| {
                            block.instructions.iter().any(|instruction| {
                                let CfgInstructionKind::Call { callee, .. } = &instruction.kind
                                else {
                                    return false;
                                };
                                targets_by_value.get(&callee.id).is_some_and(|targets| {
                                    targets.iter().any(|target| declarations.contains(target))
                                })
                            })
                        })
                    });
            if has_activation_call {
                changed |= declarations.insert(declaration);
            }
        }
        if !changed {
            return declarations;
        }
    }
}

fn find_declaration<'program>(
    program: &'program TypedCfgProgram<'_>,
    declaration: DeclarationId,
) -> Option<&'program TypedCfgFunction> {
    program.function_by_declaration(declaration)
}

pub(crate) fn synthetic_closure_declaration(code: ClosureCodeId) -> Option<DeclarationId> {
    crate::cfg_ir::typed_cfg_closure_declaration(code)
}

fn native_function_identity(function: &TypedCfgFunction) -> Option<DeclarationId> {
    function.declaration.or_else(|| {
        function
            .closure_code
            .and_then(synthetic_closure_declaration)
    })
}

fn cfg_function_identity(function: &TypedCfgFunction) -> Option<CfgFunctionIdentity> {
    function
        .declaration
        .map(CfgFunctionIdentity::Declaration)
        .or_else(|| function.closure_code.map(CfgFunctionIdentity::Closure))
}

#[cfg(feature = "solution-native-baseline")]
fn is_native_callable_declaration(
    program: &TypedCfgProgram<'_>,
    declaration: DeclarationId,
) -> bool {
    let Some(function) = find_declaration(program, declaration) else {
        return false;
    };
    function.captures.is_empty()
        && function.parameters.iter().all(|parameter| {
            native_value_tag(program, parameter.ty).is_some_and(|tag| {
                matches!(
                    tag,
                    VJ_VALUE_INT
                        | VJ_VALUE_BOOL
                        | VJ_VALUE_FLOAT64
                        | VJ_VALUE_HEAP_HANDLE
                        | VJ_VALUE_FUNCTION_ID
                )
            })
        })
        && function
            .result
            .is_some_and(|result| is_native_callable_result(program, result))
}

#[cfg(feature = "solution-native-baseline")]
fn is_native_callable_result(program: &TypedCfgProgram<'_>, ty: crate::types::TypeId) -> bool {
    is_builtin(program, Some(ty), BuiltinType::Int)
        || is_builtin(program, Some(ty), BuiltinType::Bool)
        || is_builtin(program, Some(ty), BuiltinType::Float)
        || is_builtin(program, Some(ty), BuiltinType::String)
        || is_function_type(program, ty)
        || is_native_supported_struct(program, ty)
        || is_native_unit_enum(program, ty)
        || is_native_payload_enum(program, ty)
        || matches!(
            program.types().get(ty),
            Ok(TypeKind::Task(result))
                if is_native_task_completion_result(program, *result)
        )
}

#[cfg(feature = "solution-native-baseline")]
fn is_native_task_completion_result(
    program: &TypedCfgProgram<'_>,
    ty: crate::types::TypeId,
) -> bool {
    is_builtin(program, Some(ty), BuiltinType::Void)
        || is_builtin(program, Some(ty), BuiltinType::Int)
        || is_builtin(program, Some(ty), BuiltinType::Bool)
        || is_builtin(program, Some(ty), BuiltinType::Float)
        || is_builtin(program, Some(ty), BuiltinType::String)
        || is_builtin(program, Some(ty), BuiltinType::Bytes)
        || is_native_optional_heap_value(program, ty)
        || is_native_supported_struct(program, ty)
        || is_native_unit_enum(program, ty)
        || is_native_payload_enum(program, ty)
        || matches!(
            program.types().get(ty),
            Ok(TypeKind::Array(element))
                if is_native_task_completion_array_element(program, *element)
        )
}

#[cfg(feature = "solution-native-baseline")]
fn is_native_task_completion_array_element(
    program: &TypedCfgProgram<'_>,
    ty: crate::types::TypeId,
) -> bool {
    is_builtin(program, Some(ty), BuiltinType::Int)
        || is_builtin(program, Some(ty), BuiltinType::Bool)
        || is_builtin(program, Some(ty), BuiltinType::Float)
        || is_builtin(program, Some(ty), BuiltinType::String)
        || is_builtin(program, Some(ty), BuiltinType::Bytes)
        || is_native_optional_heap_value(program, ty)
        || is_function_type(program, ty)
        || is_native_unit_enum(program, ty)
        || is_native_supported_struct(program, ty)
        || is_native_payload_enum(program, ty)
        || matches!(
            program.types().get(ty),
            Ok(TypeKind::Array(element))
                if is_native_task_completion_array_element(program, *element)
        )
}

#[cfg(feature = "solution-native-baseline")]
fn native_function_type_matches(
    program: &TypedCfgProgram<'_>,
    function_type: crate::types::TypeId,
    declaration: DeclarationId,
) -> bool {
    let Some(function) = find_declaration(program, declaration) else {
        return false;
    };
    function.captures.is_empty()
        && native_closure_signature_matches(program, function_type, function)
        && is_native_callable_declaration(program, declaration)
}

#[cfg(feature = "solution-native-baseline")]
fn native_closure_type_matches(
    program: &TypedCfgProgram<'_>,
    function_type: crate::types::TypeId,
    declaration: DeclarationId,
    captures: &[crate::cfg_ir::CfgCapture],
) -> bool {
    let Some(function) = find_declaration(program, declaration) else {
        return false;
    };
    function.closure_code.is_some()
        && function.captures.len() == captures.len()
        && function
            .captures
            .iter()
            .zip(captures)
            .all(|(expected, actual)| {
                expected.ty == actual.ty
                    && expected.mode == actual.mode
                    && (is_function_type(program, actual.ty)
                        || native_value_tag(program, actual.ty).is_some_and(|tag| {
                            matches!(
                                tag,
                                VJ_VALUE_INT
                                    | VJ_VALUE_BOOL
                                    | VJ_VALUE_FLOAT64
                                    | VJ_VALUE_HEAP_HANDLE
                                    | VJ_VALUE_TASK_HANDLE
                            )
                        }))
            })
        && native_closure_signature_matches(program, function_type, function)
}

#[cfg(feature = "solution-native-baseline")]
pub(crate) fn native_closure_signature_matches(
    program: &TypedCfgProgram<'_>,
    function_type: crate::types::TypeId,
    function: &TypedCfgFunction,
) -> bool {
    let Ok(TypeKind::Function { parameters, result }) = program.types().get(function_type) else {
        return false;
    };
    let result_matches = if function.asynchronous {
        matches!(
            program.types().get(*result),
            Ok(TypeKind::Task(result_type)) if function.result == Some(*result_type)
        )
    } else {
        function.result == Some(*result)
    };
    parameters.len() == function.parameters.len()
        && parameters
            .iter()
            .zip(&function.parameters)
            .all(|(parameter_type, parameter)| *parameter_type == parameter.ty)
        && function.parameters.iter().all(|parameter| {
            native_value_tag(program, parameter.ty).is_some_and(|tag| {
                matches!(
                    tag,
                    VJ_VALUE_INT
                        | VJ_VALUE_BOOL
                        | VJ_VALUE_FLOAT64
                        | VJ_VALUE_HEAP_HANDLE
                        | VJ_VALUE_FUNCTION_ID
                )
            })
        })
        && result_matches
        && function
            .result
            .is_some_and(|result| is_native_callable_result(program, result))
}

#[cfg(feature = "solution-native-baseline")]
fn native_runtime_value_matches_function_type(
    program: &TypedCfgProgram<'_>,
    state: &ExecutionState<'_>,
    value: &RuntimeValue,
    function_type: crate::types::TypeId,
) -> bool {
    match value {
        RuntimeValue::Function(declaration) => {
            native_function_type_matches(program, function_type, *declaration)
        }
        RuntimeValue::Closure(handle) => {
            state.native_closure_matches_function_type(*handle, function_type)
        }
        _ => false,
    }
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
        NativeActivation, NativeBaselineBackend, NativeCallFrameAbi, NativeCompiledCode,
        NativeCompiledFunction, NativeHostAdapter, NativeRuntimeContext, NativeSafepointRoots,
        decode_native_result, decode_native_task_result, find_entry,
    };
    use crate::cfg_ir::{
        CfgBasicBlock, CfgBlockId, CfgCallArgument, CfgCapture, CfgInstruction, CfgInstructionKind,
        CfgLiteral, CfgLocal, CfgPhiInput, CfgTerminator, CfgValue, CfgValueId, LocalSlotId,
        TypedCfgFunction, TypedCfgModule, TypedCfgProgram,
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
        VJ_VALUE_HEAP_HANDLE, VJ_VALUE_NULL, VJ_VALUE_TASK_HANDLE, VjNativeFrame, VjStatus, VjValue,
    };
    use crate::semantic::{DeclarationId, LocalBindingId, ModuleBinding, ResolvedValue};
    use crate::typed_hir::CaptureMode;
    use crate::types::{
        BuiltinType, ExternalFunctionSignature, ExternalType, TypeKind, TypeStore, TypeVariableId,
    };
    use std::collections::{HashMap, HashSet};
    use std::sync::Arc;

    #[test]
    fn optional_heap_fields_accept_the_native_null_sentinel() {
        crate::isolated_test_process::run(
            "native_baseline::tests::optional_heap_fields_accept_the_native_null_sentinel",
            "native_baseline::tests::optional_heap_fields_accept_the_native_null_sentinel",
            || {
                let mut types = TypeStore::new().expect("type store starts");
                let string_type = types
                    .intern(TypeKind::Builtin(BuiltinType::String))
                    .expect("string type interns");
                let optional_string_type = types
                    .intern(TypeKind::Optional(string_type))
                    .expect("optional string type interns");
                let required_string_type = types
                    .intern(TypeKind::Builtin(BuiltinType::String))
                    .expect("required string type interns");
                let program = TypedCfgProgram::from_parts(
                    &types,
                    Vec::new(),
                    Vec::new(),
                    Vec::new(),
                    HashMap::new(),
                    HashMap::new(),
                );

                assert!(super::native_value_tag_matches_type(
                    &program,
                    optional_string_type,
                    VJ_VALUE_NULL
                ));
                assert!(super::native_value_tag_matches_type(
                    &program,
                    optional_string_type,
                    VJ_VALUE_HEAP_HANDLE
                ));
                assert!(!super::native_value_tag_matches_type(
                    &program,
                    required_string_type,
                    VJ_VALUE_NULL
                ));
            },
        );
    }

    #[test]
    fn native_code_reuse_checks_direct_callee_frame_abi() {
        crate::isolated_test_process::run(
            "native_code_reuse_checks_direct_callee_frame_abi",
            "native_baseline::tests::native_code_reuse_checks_direct_callee_frame_abi",
            || {
                let module = ModuleId::from_index(0);
                let caller = DeclarationId {
                    module,
                    item_index: 0,
                };
                let callee = DeclarationId {
                    module,
                    item_index: 1,
                };
                let mut types = TypeStore::new().expect("type store starts");
                let int_type = types
                    .intern(TypeKind::Builtin(BuiltinType::Int))
                    .expect("integer type interns");
                let callee_value = CfgValue {
                    id: CfgValueId(0),
                    ty: int_type,
                };
                let caller_function = TypedCfgFunction {
                    module,
                    declaration: Some(caller),
                    closure_code: None,
                    asynchronous: false,
                    parameters: Vec::new(),
                    captures: Vec::new(),
                    result: None,
                    entry: CfgBlockId(0),
                    locals: Vec::new(),
                    local_count: 0,
                    value_count: 1,
                    blocks: vec![CfgBasicBlock {
                        id: CfgBlockId(0),
                        instructions: vec![CfgInstruction {
                            source: crate::syntax::Span { start: 0, end: 0 },
                            result: None,
                            kind: CfgInstructionKind::Call {
                                callee: callee_value,
                                arguments: Vec::new(),
                            },
                        }],
                        terminator: CfgTerminator::Return(None),
                    }],
                };
                let callable_targets =
                    HashMap::from([(caller, HashMap::from([(callee_value.id, vec![callee])]))]);
                let callable_inputs =
                    HashMap::from([(caller, super::NativeFunctionInputs::default())]);
                let frame_parameters = HashMap::from([(callee, HashSet::from([0]))]);
                let frame_returns = HashSet::new();
                let cached = NativeCompiledCode {
                    declaration: caller,
                    callable_targets: callable_targets[&caller].clone(),
                    inputs: super::NativeFunctionInputs::default(),
                    frame_parameter_indices: HashSet::new(),
                    frame_return: false,
                    direct_callee_frame_abis: HashMap::from([(
                        callee,
                        NativeCallFrameAbi {
                            parameter_indices: HashSet::from([0]),
                            returns_in_frame: false,
                        },
                    )]),
                    address: 1,
                };
                let cached_code = [cached];
                assert!(
                    super::reusable_native_code(
                        &caller_function,
                        caller,
                        &callable_targets,
                        &callable_inputs,
                        &frame_parameters,
                        &frame_returns,
                        &cached_code,
                    )
                    .is_some()
                );

                let changed_parameters = HashMap::new();
                assert!(
                    super::reusable_native_code(
                        &caller_function,
                        caller,
                        &callable_targets,
                        &callable_inputs,
                        &changed_parameters,
                        &frame_returns,
                        &cached_code,
                    )
                    .is_none()
                );

                let changed_return = HashSet::from([callee]);
                assert!(
                    super::reusable_native_code(
                        &caller_function,
                        caller,
                        &callable_targets,
                        &callable_inputs,
                        &frame_parameters,
                        &changed_return,
                        &cached_code,
                    )
                    .is_none()
                );
            },
        );
    }

    #[test]
    fn native_cancellation_resume_states_are_unique_per_suspend_site() {
        crate::isolated_test_process::run(
            "native_cancellation_resume_states",
            "native_baseline::tests::native_cancellation_resume_states_are_unique_per_suspend_site",
            || {
                let module = ModuleId::from_index(0);
                let block_count = 5;
                let first =
                    super::native_cancellation_resume_state(module, block_count, CfgBlockId(1))
                        .unwrap_or_else(|_| panic!("first suspension state is representable"));
                let second =
                    super::native_cancellation_resume_state(module, block_count, CfgBlockId(3))
                        .unwrap_or_else(|_| panic!("second suspension state is representable"));
                assert!(first > block_count as u32);
                assert!(second > block_count as u32);
                assert_ne!(first, second);
            },
        );
    }

    #[test]
    fn tagged_request_frame_parameter_is_sync_and_projection_only() {
        crate::isolated_test_process::run(
            "native_baseline::tests::tagged_request_frame_parameter_is_sync_and_projection_only",
            "native_baseline::tests::tagged_request_frame_parameter_is_sync_and_projection_only",
            || {
                let mut types = TypeStore::new().expect("type store starts");
                let string_type = types
                    .intern(TypeKind::Builtin(BuiltinType::String))
                    .expect("string type interns");
                let optional_string_type = types
                    .intern(TypeKind::Optional(string_type))
                    .expect("optional string type interns");
                let module = ModuleId::from_index(0);
                let request_declaration = DeclarationId {
                    module,
                    item_index: 3,
                };
                let request_type = types
                    .intern(TypeKind::Nominal {
                        declaration: request_declaration,
                        arguments: Vec::new(),
                    })
                    .expect("request type interns");
                types
                    .bind_external_nominal(
                        crate::types::ExternalNominalType {
                            module: "std.httpTypes".to_owned(),
                            name: "Request".to_owned(),
                        },
                        request_type,
                        crate::types::ExternalNominalLayout::Struct(vec![
                            crate::types::ExternalStructFieldLayout {
                                name: "multipartError".to_owned(),
                                ty: optional_string_type,
                            },
                        ]),
                    )
                    .expect("request schema binds");
                let handler_declaration = DeclarationId {
                    module,
                    item_index: 4,
                };
                let binding = LocalBindingId { module, ordinal: 0 };
                let source = crate::syntax::Span { start: 0, end: 0 };
                let request = CfgValue {
                    id: CfgValueId(0),
                    ty: request_type,
                };
                let multipart_error = CfgValue {
                    id: CfgValueId(1),
                    ty: optional_string_type,
                };
                let function = TypedCfgFunction {
                    module,
                    declaration: Some(handler_declaration),
                    closure_code: None,
                    asynchronous: false,
                    parameters: vec![crate::typed_hir::TypedParameter {
                        binding,
                        ty: request_type,
                        mutable: false,
                        variadic: false,
                    }],
                    captures: Vec::new(),
                    result: Some(optional_string_type),
                    entry: CfgBlockId(0),
                    locals: vec![CfgLocal {
                        binding,
                        slot: LocalSlotId(0),
                        ty: request_type,
                    }],
                    local_count: 1,
                    value_count: 2,
                    blocks: vec![CfgBasicBlock {
                        id: CfgBlockId(0),
                        instructions: vec![
                            CfgInstruction {
                                source,
                                result: Some(request),
                                kind: CfgInstructionKind::LoadLocal(LocalSlotId(0)),
                            },
                            CfgInstruction {
                                source,
                                result: Some(multipart_error),
                                kind: CfgInstructionKind::StructField {
                                    receiver: request,
                                    name: "multipartError".to_owned(),
                                    field_index: 0,
                                },
                            },
                        ],
                        terminator: CfgTerminator::Return(Some(multipart_error)),
                    }],
                };
                let program = TypedCfgProgram::from_parts(
                    &types,
                    vec![TypedCfgModule {
                        module,
                        constants: Vec::new(),
                        globals: Vec::new(),
                        initializer: None,
                        functions: vec![function.clone()],
                        closures: Vec::new(),
                    }],
                    Vec::new(),
                    Vec::new(),
                    HashMap::new(),
                    HashMap::new(),
                );
                let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(
                    &program,
                )
                .expect("request frame layout is checked");
                assert!(layouts.is_flat_projection_frame_record(request_type));
                assert!(!layouts.is_flat_inline_record(request_type));
                let selected = super::inline_scalar_record_values(
                    &program,
                    &function,
                    &layouts,
                    &[],
                );
                assert_eq!(selected.values, HashSet::from([CfgValueId(0)]));
                let frame_parameters = super::native_frame_parameter_indices(
                    &program,
                    &[&function],
                    DeclarationId {
                        module,
                        item_index: 99,
                    },
                    &HashSet::new(),
                    &layouts,
                    &HashMap::new(),
                );
                assert_eq!(frame_parameters.get(&handler_declaration), Some(&HashSet::from([0])));

                let mut asynchronous = function;
                asynchronous.asynchronous = true;
                assert!(super::native_tagged_projection_parameter_supported(
                    &program,
                    &asynchronous,
                    request_type,
                    &layouts,
                    &HashMap::new(),
                ) == false);
            },
        );
    }

    #[test]
    fn inline_scalar_record_selection_rejects_escape_and_phi() {
        crate::isolated_test_process::run(
            "inline_scalar_record_selection",
            "native_baseline::tests::inline_scalar_record_selection_rejects_escape_and_phi",
            || {
                let mut types = TypeStore::new().unwrap();
                let int_type = types.intern(TypeKind::Builtin(BuiltinType::Int)).unwrap();
                let module = ModuleId::from_index(0);
                let declaration = DeclarationId {
                    module,
                    item_index: 0,
                };
                let pair_type = types
                    .intern(TypeKind::Nominal {
                        declaration,
                        arguments: Vec::new(),
                    })
                    .unwrap();
                let value = |index, ty| CfgValue {
                    id: CfgValueId(index),
                    ty,
                };
                let source = crate::syntax::Span { start: 0, end: 0 };
                let function = TypedCfgFunction {
                    module,
                    declaration: Some(declaration),
                    closure_code: None,
                    asynchronous: false,
                    parameters: Vec::new(),
                    captures: Vec::new(),
                    result: Some(int_type),
                    entry: CfgBlockId(0),
                    locals: Vec::new(),
                    local_count: 0,
                    value_count: 7,
                    blocks: vec![CfgBasicBlock {
                        id: CfgBlockId(0),
                        instructions: vec![
                            CfgInstruction {
                                source,
                                result: Some(value(0, int_type)),
                                kind: CfgInstructionKind::Literal(CfgLiteral::Integer(
                                    "19".to_owned(),
                                )),
                            },
                            CfgInstruction {
                                source,
                                result: Some(value(1, int_type)),
                                kind: CfgInstructionKind::Literal(CfgLiteral::Integer(
                                    "23".to_owned(),
                                )),
                            },
                            CfgInstruction {
                                source,
                                result: Some(value(2, pair_type)),
                                kind: CfgInstructionKind::MakeStruct {
                                    declaration,
                                    fields: vec![
                                        ("left".to_owned(), 0, value(0, int_type)),
                                        ("right".to_owned(), 1, value(1, int_type)),
                                    ],
                                },
                            },
                            CfgInstruction {
                                source,
                                result: Some(value(3, int_type)),
                                kind: CfgInstructionKind::StructField {
                                    receiver: value(2, pair_type),
                                    name: "left".to_owned(),
                                    field_index: 0,
                                },
                            },
                            CfgInstruction {
                                source,
                                result: Some(value(4, int_type)),
                                kind: CfgInstructionKind::StructField {
                                    receiver: value(2, pair_type),
                                    name: "right".to_owned(),
                                    field_index: 1,
                                },
                            },
                            CfgInstruction {
                                source,
                                result: Some(value(5, int_type)),
                                kind: CfgInstructionKind::Binary {
                                    operator: "+".to_owned(),
                                    left: value(3, int_type),
                                    right: value(4, int_type),
                                },
                            },
                        ],
                        terminator: CfgTerminator::Return(Some(value(5, int_type))),
                    }],
                };
                let program = TypedCfgProgram::from_parts(
                    &types,
                    vec![TypedCfgModule {
                        module,
                        constants: Vec::new(),
                        globals: Vec::new(),
                        initializer: None,
                        functions: vec![function.clone()],
                        closures: Vec::new(),
                    }],
                    Vec::new(),
                    Vec::new(),
                    HashMap::new(),
                    HashMap::new(),
                );
                let layouts =
                    crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&program)
                        .unwrap();
                let selected =
                    super::inline_scalar_record_values(&program, &function, &layouts, &[]);
                assert_eq!(selected.values, HashSet::from([CfgValueId(2)]));
                assert!(selected.locals.is_empty());

                let mut escaping = function.clone();
                escaping.blocks[0].instructions.push(CfgInstruction {
                    source,
                    result: None,
                    kind: CfgInstructionKind::StoreLocal {
                        slot: LocalSlotId(0),
                        value: value(2, pair_type),
                    },
                });
                let selected =
                    super::inline_scalar_record_values(&program, &escaping, &layouts, &[]);
                assert!(selected.values.is_empty());
                assert!(selected.locals.is_empty());

                let mut phi_escape = function.clone();
                phi_escape.blocks[0].instructions.push(CfgInstruction {
                    source,
                    result: Some(value(6, pair_type)),
                    kind: CfgInstructionKind::Phi(vec![CfgPhiInput {
                        predecessor: CfgBlockId(0),
                        value: value(2, pair_type),
                    }]),
                });
                phi_escape.result = Some(pair_type);
                phi_escape.blocks[0].terminator = CfgTerminator::Return(Some(value(6, pair_type)));
                let selected =
                    super::inline_scalar_record_values(&program, &phi_escape, &layouts, &[]);
                assert!(selected.values.is_empty());

                let mut local_record = function.clone();
                local_record.locals = vec![
                    CfgLocal {
                        binding: LocalBindingId { module, ordinal: 0 },
                        slot: LocalSlotId(1),
                        ty: int_type,
                    },
                    CfgLocal {
                        binding: LocalBindingId { module, ordinal: 1 },
                        slot: LocalSlotId(0),
                        ty: pair_type,
                    },
                ];
                local_record.local_count = 2;
                local_record.value_count = 8;
                local_record.blocks[0].instructions.extend([
                    CfgInstruction {
                        source,
                        result: None,
                        kind: CfgInstructionKind::StoreLocal {
                            slot: LocalSlotId(0),
                            value: value(2, pair_type),
                        },
                    },
                    CfgInstruction {
                        source,
                        result: Some(value(6, pair_type)),
                        kind: CfgInstructionKind::LoadLocal(LocalSlotId(0)),
                    },
                    CfgInstruction {
                        source,
                        result: Some(value(7, int_type)),
                        kind: CfgInstructionKind::StructField {
                            receiver: value(6, pair_type),
                            name: "left".to_owned(),
                            field_index: 0,
                        },
                    },
                ]);
                local_record.blocks[0].terminator = CfgTerminator::Return(Some(value(7, int_type)));
                let selected =
                    super::inline_scalar_record_values(&program, &local_record, &layouts, &[]);
                assert_eq!(
                    selected.locals,
                    HashMap::from([(LocalSlotId(0), CfgValueId(2))])
                );
                assert!(selected.values.contains(&CfgValueId(6)));
                assert_eq!(selected.origins.get(&CfgValueId(6)), Some(&CfgValueId(2)));

                let mut uninitialized_path = local_record.clone();
                uninitialized_path.blocks[0].instructions.splice(
                    0..0,
                    [
                        CfgInstruction {
                            source,
                            result: Some(value(8, pair_type)),
                            kind: CfgInstructionKind::LoadLocal(LocalSlotId(0)),
                        },
                        CfgInstruction {
                            source,
                            result: Some(value(9, int_type)),
                            kind: CfgInstructionKind::StructField {
                                receiver: value(8, pair_type),
                                name: "left".to_owned(),
                                field_index: 0,
                            },
                        },
                    ],
                );
                uninitialized_path.value_count = 10;
                let selected = super::inline_scalar_record_values(
                    &program,
                    &uninitialized_path,
                    &layouts,
                    &[],
                );
                assert!(selected.locals.is_empty());

                let mut captured_local = local_record;
                captured_local.blocks[0].instructions.push(CfgInstruction {
                    source,
                    result: Some(value(8, int_type)),
                    kind: CfgInstructionKind::MakeClosure {
                        code: crate::typed_hir::ClosureCodeId {
                            module,
                            span: source,
                        },
                        captures: vec![CfgCapture {
                            slot: LocalSlotId(0),
                            mode: CaptureMode::Value,
                            ty: pair_type,
                        }],
                    },
                });
                captured_local.value_count = 9;
                let selected =
                    super::inline_scalar_record_values(&program, &captured_local, &layouts, &[]);
                assert!(selected.locals.is_empty());
            },
        );
    }

    #[test]
    fn native_type_closure_rejects_nested_unresolved_variables() {
        crate::isolated_test_process::run(
            "native_type_variable_closure",
            "native_baseline::tests::native_type_closure_rejects_nested_unresolved_variables",
            || {
                let mut types = TypeStore::new().unwrap();
                let owner = DeclarationId {
                    module: ModuleId::from_index(0),
                    item_index: 0,
                };
                let variable = types
                    .intern(TypeKind::Variable(TypeVariableId::new(owner, 0)))
                    .unwrap();
                let nested = types.intern(TypeKind::Array(variable)).unwrap();
                let nested = types.intern(TypeKind::Optional(nested)).unwrap();
                let concrete = types.intern(TypeKind::Builtin(BuiltinType::Int)).unwrap();

                assert!(super::native_type_contains_unresolved_variable(
                    &types, nested
                ));
                assert!(!super::native_type_contains_unresolved_variable(
                    &types, concrete
                ));
            },
        );
    }

    #[test]
    fn native_heap_result_rejects_string_bytes_tag_confusion() {
        crate::isolated_test_process::run(
            "native_heap_result_type",
            "native_baseline::tests::native_heap_result_rejects_string_bytes_tag_confusion",
            || {
                let mut types = TypeStore::new().unwrap();
                let string_type = types
                    .intern(TypeKind::Builtin(BuiltinType::String))
                    .unwrap();
                let bytes_type = types.intern(TypeKind::Builtin(BuiltinType::Bytes)).unwrap();
                let program = TypedCfgProgram::from_parts(
                    &types,
                    Vec::new(),
                    Vec::new(),
                    Vec::new(),
                    HashMap::new(),
                    HashMap::new(),
                );
                let mut state = ExecutionState::new(&program).unwrap();
                let bytes = state
                    .insert_native_bytes(bytes::Bytes::from_static(b"bytes"))
                    .unwrap();
                let string = state
                    .intern_native_string(Arc::<str>::from("string"))
                    .unwrap();

                assert!(matches!(
                    decode_native_result(&program, &state, string, string_type),
                    Ok(RuntimeValue::String(value)) if value.as_ref() == "string"
                ));
                assert!(matches!(
                    decode_native_result(&program, &state, bytes, bytes_type),
                    Ok(RuntimeValue::Bytes(value)) if value.as_ref() == b"bytes"
                ));
                assert!(matches!(
                    decode_native_result(&program, &state, bytes, string_type),
                    Err(RuntimeError {
                        kind: RuntimeErrorKind::TaskResultTypeMismatch,
                        ..
                    })
                ));
                assert!(matches!(
                    decode_native_result(&program, &state, string, bytes_type),
                    Err(RuntimeError {
                        kind: RuntimeErrorKind::TaskResultTypeMismatch,
                        ..
                    })
                ));
            },
        );
    }

    #[test]
    fn native_abi_struct_field_validation_preserves_tag_and_nominal_checks() {
        crate::isolated_test_process::run(
            "native_abi_struct_field_validation",
            "native_baseline::tests::native_abi_struct_field_validation_preserves_tag_and_nominal_checks",
            || {
                let mut types = TypeStore::new().unwrap();
                let int_type = types.intern(TypeKind::Builtin(BuiltinType::Int)).unwrap();
                let bool_type = types.intern(TypeKind::Builtin(BuiltinType::Bool)).unwrap();
                let expected = DeclarationId {
                    module: ModuleId::from_index(0),
                    item_index: 0,
                };
                let other = DeclarationId {
                    module: ModuleId::from_index(0),
                    item_index: 1,
                };
                let expected_type = types
                    .intern(TypeKind::Nominal {
                        declaration: expected,
                        arguments: Vec::new(),
                    })
                    .unwrap();
                let other_type = types
                    .intern(TypeKind::Nominal {
                        declaration: other,
                        arguments: Vec::new(),
                    })
                    .unwrap();
                let unit_enum = DeclarationId {
                    module: ModuleId::from_index(0),
                    item_index: 2,
                };
                let unit_enum_type = types
                    .intern(TypeKind::Nominal {
                        declaration: unit_enum,
                        arguments: Vec::new(),
                    })
                    .unwrap();
                let program = TypedCfgProgram::from_parts(
                    &types,
                    Vec::new(),
                    Vec::new(),
                    Vec::new(),
                    HashMap::new(),
                    HashMap::from([((unit_enum, 0), 0), ((unit_enum, 1), 0)]),
                );
                let mut state = ExecutionState::new(&program).unwrap();
                let nominal = state
                    .create_native_struct_from_abi(expected_type, Vec::new())
                    .unwrap();

                assert!(super::native_abi_value_matches_field_type(
                    &state,
                    &program,
                    VjValue::integer(7),
                    int_type,
                ));
                assert!(super::native_abi_value_matches_field_type(
                    &state,
                    &program,
                    VjValue::boolean(true),
                    bool_type,
                ));
                assert!(!super::native_abi_value_matches_field_type(
                    &state,
                    &program,
                    VjValue {
                        tag: crate::native_abi::VJ_VALUE_BOOL,
                        auxiliary: 0,
                        payload: 2,
                    },
                    bool_type,
                ));
                assert!(super::native_abi_value_matches_field_type(
                    &state,
                    &program,
                    VjValue::integer(1),
                    unit_enum_type,
                ));
                assert!(!super::native_abi_value_matches_field_type(
                    &state,
                    &program,
                    VjValue::integer(2),
                    unit_enum_type,
                ));
                assert!(state.native_heap_value_matches_prevalidated_type(
                    nominal,
                    expected_type,
                    &program,
                ));
                assert!(!state.native_heap_value_matches_prevalidated_type(
                    nominal,
                    other_type,
                    &program,
                ));
            },
        );
    }

    #[test]
    fn native_task_result_rejects_wrong_inner_type() {
        crate::isolated_test_process::run(
            "native_task_result_type",
            "native_baseline::tests::native_task_result_rejects_wrong_inner_type",
            || {
                let mut types = TypeStore::new().unwrap();
                let int = types.intern(TypeKind::Builtin(BuiltinType::Int)).unwrap();
                let string = types
                    .intern(TypeKind::Builtin(BuiltinType::String))
                    .unwrap();
                let task_int = types.intern(TypeKind::Task(int)).unwrap();
                let task_string = types.intern(TypeKind::Task(string)).unwrap();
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
                let mut native_type_tags = vec![None; program.types().len()];
                native_type_tags[task_int.index() as usize] = Some(VJ_VALUE_TASK_HANDLE);
                native_type_tags[task_string.index() as usize] = Some(VJ_VALUE_TASK_HANDLE);
                state.set_native_type_facts(
                    program.types().arena_id(),
                    native_type_tags,
                    vec![None; program.types().len()],
                );
                let mut host = TaskCreatingHost::default();
                let mut adapter = NativeHostAdapter {
                    program: &program,
                    host: &mut host,
                    state: &mut state,
                    error: None,
                };
                let handle = adapter
                    .call(0, 0, VJ_VALUE_TASK_HANDLE, task_int.index(), &[])
                    .unwrap();
                drop(adapter);

                assert!(matches!(
                    decode_native_result(&program, &state, handle, task_int),
                    Ok(RuntimeValue::Task(_))
                ));
                assert!(matches!(
                    decode_native_result(&program, &state, handle, task_string),
                    Err(RuntimeError {
                        kind: RuntimeErrorKind::TaskResultTypeMismatch,
                        ..
                    })
                ));
                assert!(matches!(
                    decode_native_task_result(&program, &state, handle, task_int),
                    Ok(RuntimeValue::Task(_))
                ));
                assert!(matches!(
                    decode_native_task_result(&program, &state, handle, task_string),
                    Err(RuntimeError {
                        kind: RuntimeErrorKind::TaskResultTypeMismatch,
                        ..
                    })
                ));
            },
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_helper_safepoint_snapshot_includes_arguments_and_activation_slots() {
        crate::isolate_test!(native_helper_safepoint_snapshot_includes_arguments_and_activation_slots, __isolated_body_native_helper_safepoint_snapshot_includes_arguments_and_activation_slots);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_helper_safepoint_snapshot_includes_arguments_and_activation_slots() {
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
        let nullable_sentinel = VjValue {
            tag: VJ_VALUE_HEAP_HANDLE,
            auxiliary: 9,
            payload: 0,
        };
        let parent_root = VjValue {
            tag: VJ_VALUE_HEAP_HANDLE,
            auxiliary: 9,
            payload: (8_u64 << 32) | 23,
        };
        let scalar_root = VjValue::integer(99);
        let unpublished_root = VjValue {
            tag: VJ_VALUE_HEAP_HANDLE,
            auxiliary: 9,
            payload: (9_u64 << 32) | 24,
        };
        let generated_values = [generated_register_root, scalar_root, nullable_sentinel];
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
        let mut slots = [frame_root.payload, unpublished_root.payload];
        let slot_tags = [frame_root.tag, unpublished_root.tag];
        let mut slot_initialized = [1, 0];
        let frame_arguments = [VjValue::integer(4)];
        let frame = VjNativeFrame {
            resume_state: 0,
            slot_count: slots.len() as u32,
            values: slots.as_mut_ptr(),
            slot_tags: slot_tags.as_ptr(),
            argument_count: frame_arguments.len() as u32,
            reserved: 0,
            arguments: frame_arguments.as_ptr(),
            awaited_task: VjValue::null(),
            resume_value: VjValue::null(),
            result: VjValue::null(),
            initialized: slot_initialized.as_mut_ptr(),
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
        assert!(!roots.contains(&unpublished_root));
        assert!(roots.contains(&generated_root));
        assert!(roots.contains(&parent_root));
        assert!(!roots.contains(&VjValue::integer(4)));
        assert!(!roots.contains(&scalar_root));
        assert!(!roots.contains(&nullable_sentinel));
    }

    #[test]
    fn native_internal_call_abi_rejects_async_functions() {
        crate::isolate_test!(
            native_internal_call_abi_rejects_async_functions,
            __isolated_body_native_internal_call_abi_rejects_async_functions
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_native_internal_call_abi_rejects_async_functions() {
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

        let error = super::validate_native_signature(&program, &function, false, &[], &[], &[])
            .unwrap_err();
        assert_eq!(
            error.message,
            "native async functions must enter through the runtime task-creation boundary"
        );
    }

    #[test]
    fn native_task_continuations_publish_managed_handles_for_gc_tracing() {
        crate::isolate_test!(
            native_task_continuations_publish_managed_handles_for_gc_tracing,
            __isolated_body_native_task_continuations_publish_managed_handles_for_gc_tracing
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_native_task_continuations_publish_managed_handles_for_gc_tracing() {
        let mut activation = NativeActivation::default();
        assert!(activation.is_root_safe());
        let handle = VjValue {
            tag: VJ_VALUE_HEAP_HANDLE,
            auxiliary: 1,
            payload: 1,
        };
        let nullable_sentinel = VjValue {
            tag: VJ_VALUE_HEAP_HANDLE,
            auxiliary: 1,
            payload: 0,
        };
        let closure_handle = VjValue {
            tag: VJ_VALUE_HEAP_HANDLE,
            auxiliary: 7,
            payload: (3_u64 << 32) | 5,
        };
        let closure_reference = VjValue::native_closure_reference(closure_handle).unwrap();
        for (index, value) in [handle, nullable_sentinel, closure_reference]
            .into_iter()
            .enumerate()
        {
            activation.set_test_continuation_slot(index, value);
        }
        assert!(activation.is_root_safe());
        assert_eq!(
            activation.runtime_value_handles(7).collect::<Vec<_>>(),
            [
                VjValue {
                    auxiliary: 0,
                    ..handle
                },
                closure_handle,
            ]
        );
        activation.slots.clear();
        activation.slot_tags = Arc::from([]);
        activation.slot_initialized.clear();
        activation.awaited_task = VjValue {
            tag: VJ_VALUE_TASK_HANDLE,
            auxiliary: 1,
            payload: 1,
        };
        assert!(activation.is_root_safe());
        assert_eq!(activation.runtime_task_handles().collect::<Vec<_>>(), []);
        activation.awaited_task = VjValue::null();
        activation.set_test_continuation_slot(
            0,
            VjValue {
                tag: VJ_VALUE_TASK_HANDLE,
                auxiliary: 1,
                payload: 2,
            },
        );
        assert_eq!(
            activation.runtime_task_handles().collect::<Vec<_>>(),
            [VjValue {
                tag: VJ_VALUE_TASK_HANDLE,
                auxiliary: 0,
                payload: 2,
            }]
        );
    }

    #[test]
    fn native_task_continuation_stores_success_or_failure_for_resume() {
        crate::isolate_test!(
            native_task_continuation_stores_success_or_failure_for_resume,
            __isolated_body_native_task_continuation_stores_success_or_failure_for_resume
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_native_task_continuation_stores_success_or_failure_for_resume() {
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
                && !frame.slot_tags.is_null()
                && !frame.initialized.is_null()
                && !frame.arguments.is_null() =>
            {
                // SAFETY: pointer/count validation above confirms each record
                // is present in the invocation-owned backing storage.
                let argument = unsafe { *frame.arguments };
                unsafe {
                    *frame.values = argument.payload;
                    *frame.initialized = 1;
                }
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
                && !frame.slot_tags.is_null()
                && !frame.initialized.is_null()
                && frame.arguments.is_null()
                && frame.awaited_task == VjValue::null()
                && frame.resume_value == VjValue::integer(17) =>
            {
                // SAFETY: the owned activation still supplies one slot.
                let spilled = unsafe {
                    VjValue {
                        tag: *frame.slot_tags,
                        auxiliary: 0,
                        payload: *frame.values,
                    }
                };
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
        crate::isolate_test!(
            native_activation_keeps_continuation_slots_separate_from_call_arguments,
            __isolated_body_native_activation_keeps_continuation_slots_separate_from_call_arguments
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_native_activation_keeps_continuation_slots_separate_from_call_arguments() {
        let mut activation = NativeActivation {
            slot_tags: Arc::from([crate::native_abi::VJ_VALUE_INT]),
            ..NativeActivation::with_slot_count(1)
        };
        let arguments = [VjValue::integer(17)];
        assert_eq!(
            activation.invoke(resumable_activation_probe, std::ptr::null_mut(), &arguments,),
            Some(VjStatus::PENDING)
        );
        assert_eq!(activation.resume_state, 7);
        assert_eq!(activation.slots, [arguments[0].payload]);
        assert_eq!(activation.slot_tags.as_ref(), [arguments[0].tag]);
        assert_eq!(activation.slot_initialized, [1]);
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

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_activation_pool_reuses_cleared_frame_buffers() {
        crate::isolate_test!(
            native_activation_pool_reuses_cleared_frame_buffers,
            __isolated_body_native_activation_pool_reuses_cleared_frame_buffers
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_activation_pool_reuses_cleared_frame_buffers() {
        let mut pool = super::NativeActivationPool::default();
        let cancellation_resume_states = Arc::new(HashMap::from([(0, 1)]));
        let slot_tags: Arc<[u32]> = Arc::from([
            crate::native_abi::VJ_VALUE_INT,
            crate::native_abi::VJ_VALUE_HEAP_HANDLE,
            VJ_VALUE_TASK_HANDLE,
        ]);
        let mut activation = pool.take(3, 2, cancellation_resume_states.clone(), slot_tags.clone());
        activation.resume_state = 7;
        activation.cancellation_unwinding = true;
        activation.slots.copy_from_slice(&[11, 22, 33]);
        activation.slot_initialized.copy_from_slice(&[1, 1, 1]);
        activation.set_initial_arguments_from_native(&[
            VjValue::integer(5),
            VjValue {
                tag: crate::native_abi::VJ_VALUE_HEAP_HANDLE,
                auxiliary: 42,
                payload: 9,
            },
        ]);
        activation.awaited_task = VjValue {
            tag: VJ_VALUE_TASK_HANDLE,
            auxiliary: 43,
            payload: 10,
        };
        activation.resume_value = VjValue::integer(12);
        activation.resume_error = Some(RuntimeError::global(RuntimeErrorKind::Cancelled));
        activation.result = VjValue::integer(13);
        let slot_buffer = activation.slots.as_ptr();
        let tag_buffer = activation.slot_tags.as_ptr();
        let argument_buffer = activation.initial_arguments.as_ptr();

        pool.recycle(activation);

        let mut reused = pool.take(3, 1, Arc::new(HashMap::new()), slot_tags.clone());
        assert_eq!(reused.slots.as_ptr(), slot_buffer);
        assert_eq!(reused.slot_tags.as_ptr(), tag_buffer);
        assert_eq!(reused.initial_arguments.as_ptr(), argument_buffer);
        assert_eq!(reused.slots, [0, 0, 0]);
        assert_eq!(reused.slot_tags.as_ref(), slot_tags.as_ref());
        assert_eq!(reused.slot_initialized, [0, 0, 0]);
        assert_eq!(reused.resume_state, 0);
        assert!(!reused.cancellation_unwinding);
        assert_eq!(reused.awaited_task, VjValue::null());
        assert_eq!(reused.resume_value, VjValue::null());
        assert_eq!(reused.resume_error, None);
        assert_eq!(reused.result, VjValue::default());

        reused.set_initial_arguments_from_native(&[VjValue {
            tag: crate::native_abi::VJ_VALUE_HEAP_HANDLE,
            auxiliary: 99,
            payload: 17,
        }]);
        assert_eq!(
            reused.initial_arguments,
            [VjValue {
                auxiliary: 0,
                tag: crate::native_abi::VJ_VALUE_HEAP_HANDLE,
                payload: 17,
            }]
        );
        assert!(pool.free_by_slot_count.is_empty());
        assert!(!Arc::ptr_eq(
            &reused.cancellation_resume_states,
            &cancellation_resume_states
        ));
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
        crate::isolate_test!(
            native_host_call_passes_checked_task_result_type_to_host_context,
            __isolated_body_native_host_call_passes_checked_task_result_type_to_host_context
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_native_host_call_passes_checked_task_result_type_to_host_context() {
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
        let mut native_type_tags = vec![None; program.types().len()];
        native_type_tags[task_int.index() as usize] = Some(VJ_VALUE_TASK_HANDLE);
        state.set_native_type_facts(
            program.types().arena_id(),
            native_type_tags,
            vec![None; program.types().len()],
        );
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
        crate::isolate_test!(
            native_generated_suspend_and_resume_preserve_task_result_type,
            __isolated_body_native_generated_suspend_and_resume_preserve_task_result_type
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_native_generated_suspend_and_resume_preserve_task_result_type() {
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
                        cancel: CfgBlockId(2),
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
                CfgBasicBlock {
                    id: CfgBlockId(2),
                    instructions: Vec::new(),
                    terminator: CfgTerminator::Cancelled,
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
        let mut native_type_tags = vec![None; program.types().len()];
        native_type_tags[task_int.index() as usize] = Some(VJ_VALUE_TASK_HANDLE);
        state.set_native_type_facts(
            program.types().arena_id(),
            native_type_tags,
            vec![None; program.types().len()],
        );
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
            defer_async_child: 0,
            defer_call_result: 0,
            pending_async_child: None,
            pending_call_result: 0,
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
        assert_eq!(
            VjValue {
                tag: activation.slot_tags[0],
                auxiliary: 0,
                payload: activation.slots[0],
            }
            .as_integer(),
            Some(10)
        );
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
            defer_async_child: 0,
            defer_call_result: 0,
            pending_async_child: None,
            pending_call_result: 0,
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
        crate::isolate_test!(
            native_host_task_uses_the_shared_interpreter_completion_owner,
            __isolated_body_native_host_task_uses_the_shared_interpreter_completion_owner
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_native_host_task_uses_the_shared_interpreter_completion_owner() {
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
        crate::isolate_test!(
            compiles_checked_integer_cfg_to_native_machine_code,
            __isolated_body_compiles_checked_integer_cfg_to_native_machine_code
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_compiles_checked_integer_cfg_to_native_machine_code() {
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
        let mut reference_host = NoHost;
        let mut reference_interpreter =
            crate::execution::Interpreter::new(&program, &mut reference_host).unwrap();
        let reference_result = reference_interpreter.run_entry(entry, Vec::new()).unwrap();
        assert_eq!(reference_result, RuntimeValue::Integer(42));

        let mut backend = NativeBaselineBackend;
        let mut state = ExecutionState::new(&program).unwrap();
        let function = find_entry(&program, entry).unwrap();
        let compiled = NativeCompiledFunction::compile(&program, function)
            .unwrap_or_else(|error| panic!("native CFG compilation failed: {}", error.message));
        let result = backend
            .execute_entry(&program, &mut state, &compiled, entry, &mut NoHost, false)
            .unwrap();
        assert_eq!(
            result, reference_result,
            "Cranelift must match the interpreter for this exact checked CFG"
        );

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
