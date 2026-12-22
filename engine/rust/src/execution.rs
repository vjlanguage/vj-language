//! Baseline execution of the checked typed CFG.
//!
//! This is the first product-oriented backend, not a source interpreter. It
//! consumes only session-checked CFG and never reparses or resolves names.

use crate::cfg_ir::{
    CfgBlockId, CfgCapture, CfgInstruction, CfgInstructionKind, CfgLiteral, CfgTemplatePart,
    CfgTerminator, CfgValue, CfgValueId, LocalSlotId, SuspensionLivenessIndex, TypedCfgFunction,
    TypedCfgProgram,
};
use crate::cfg_liveness::{CfgFunctionIdentity, CfgSuspensionLiveness};
use crate::constant_analysis::ConstantValue;
use crate::managed_heap::{HeapError, HeapId, ManagedHeap};
use crate::module_graph::{HostModule, ModuleId};
use crate::semantic::{DeclarationId, MethodDeclarationId, ModuleBinding, ResolvedValue};
use crate::syntax::Span;
use crate::typed_hir::{CaptureMode, ClosureCodeId};
use crate::types::{
    BuiltinType, ExternalNominalLayout, ExternalNominalType, TypeId, TypeKind, TypeStore, TypeVariableId,
};
use bytes::Bytes;
use std::cell::RefCell;
use std::collections::{HashMap, HashSet, VecDeque};
use std::sync::Arc;
use std::sync::atomic::{AtomicBool, AtomicU32, AtomicU64, Ordering};
use std::time::Duration;

const TASK_COLLECTION_ALLOCATION_INTERVAL: usize = 1024;
const MAX_RETAINED_EXECUTION_FRAMES: usize = 32;
const MAX_RETAINED_FRAME_SLOTS: usize = 32_768;
#[cfg(feature = "solution-tiered-jit")]
const TIERED_JIT_HOT_CALL_THRESHOLD: u32 = 16;

const MAX_ACTIVATION_DEPTH: usize = 512;
const UNKNOWN_SPAN: Span = Span { start: 0, end: 0 };
static NEXT_TASK_ARENA_ID: AtomicU32 = AtomicU32::new(1);
static NEXT_HOST_CALLBACK_HANDLE: AtomicU64 = AtomicU64::new(1);

#[derive(Clone, Copy, Debug, Eq, Hash, PartialEq)]
pub struct TaskId {
    arena: u32,
    slot: usize,
    generation: u32,
}

/// A shared cancellation signal for work owned by one interpreter. Tasks
/// started in a scope inherit cancellation; cancellation is never addressed by
/// an individual shared task handle.
#[derive(Clone)]
pub struct CancellationScope {
    arena: u32,
    state: Arc<CancellationState>,
}

#[derive(Clone)]
pub(crate) struct WeakCancellationScope {
    identity: usize,
    state: std::sync::Weak<CancellationState>,
    cancellation_flags: Arc<[Arc<AtomicBool>]>,
}

struct CancellationState {
    request: Option<HostCallbackId>,
    cancelled: Arc<AtomicBool>,
    parent: Option<Arc<CancellationState>>,
}

impl CancellationScope {
    /// Request cooperative cancellation for this scope and its descendants.
    pub fn cancel(&self) {
        self.state.cancelled.store(true, Ordering::Release);
    }

    /// Check whether this scope or any ancestor has been cancelled.
    pub fn is_cancelled(&self) -> bool {
        let mut state = Some(self.state.as_ref());
        while let Some(current) = state {
            if current.cancelled.load(Ordering::Acquire) {
                return true;
            }
            state = current.parent.as_deref();
        }
        false
    }

    pub(crate) fn downgrade(&self) -> WeakCancellationScope {
        let mut cancellation_flags = Vec::new();
        let mut state = Some(self.state.as_ref());
        while let Some(current) = state {
            cancellation_flags.push(current.cancelled.clone());
            state = current.parent.as_deref();
        }
        WeakCancellationScope {
            identity: Arc::as_ptr(&self.state) as usize,
            state: Arc::downgrade(&self.state),
            cancellation_flags: cancellation_flags.into(),
        }
    }

    /// Create a child scope. Parent cancellation is inherited, while child
    /// cancellation does not affect its parent or siblings.
    pub fn child(&self) -> Self {
        self.child_with_request(self.state.request)
    }

    fn child_with_request(&self, request: Option<HostCallbackId>) -> Self {
        Self {
            arena: self.arena,
            state: Arc::new(CancellationState {
                request,
                cancelled: Arc::new(AtomicBool::new(false)),
                parent: Some(self.state.clone()),
            }),
        }
    }

    #[cfg(test)]
    pub(crate) fn isolated_test_root() -> Self {
        Self {
            arena: 0,
            state: Arc::new(CancellationState {
                request: None,
                cancelled: Arc::new(AtomicBool::new(false)),
                parent: None,
            }),
        }
    }
}

impl WeakCancellationScope {
    pub(crate) fn identity(&self) -> usize {
        self.identity
    }

    pub(crate) fn is_alive(&self) -> bool {
        self.state.strong_count() != 0
    }

    pub(crate) fn is_cancelled(&self) -> bool {
        self.cancellation_flags
            .iter()
            .any(|flag| flag.load(Ordering::Acquire))
    }
}

#[derive(Clone, Debug, PartialEq)]
pub enum RuntimeValue {
    Null,
    Undefined,
    Boolean(bool),
    Integer(i64),
    Float(f64),
    String(Arc<str>),
    Bytes(Bytes),
    Array(Arc<Vec<RuntimeValue>>),
    Object(Arc<[(String, RuntimeValue)]>),
    Struct {
        declaration: DeclarationId,
        type_arguments: Arc<[TypeId]>,
        fields: Arc<[(String, RuntimeValue)]>,
    },
    Enum {
        declaration: DeclarationId,
        variant: usize,
        payload: Arc<[RuntimeValue]>,
    },
    EnumConstructor {
        declaration: DeclarationId,
        variant: usize,
    },
    /// Opaque, session-local route metadata returned by the HTTP router host.
    /// Its source-visible `routeCount` field is retained, while matching
    /// authority remains in the immutable host-owned index.
    HttpRouteIndex(HttpRouteIndexValue),
    Function(DeclarationId),
    Closure(HeapId),
    Cell(HeapId),
    HostCallable(ResolvedValue),
    Task(TaskId),
}

fn shared_type_arguments(arguments: &[TypeId]) -> Arc<[TypeId]> {
    if arguments.is_empty() {
        Arc::default()
    } else {
        Arc::from(arguments)
    }
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct HttpRouteIndexValue {
    declaration: DeclarationId,
    owner: u32,
    index: Arc<crate::http_route_index::HttpRouteIndex>,
}

impl HttpRouteIndexValue {
    pub(crate) fn new(
        declaration: DeclarationId,
        owner: u32,
        index: crate::http_route_index::HttpRouteIndex,
    ) -> Self {
        Self {
            declaration,
            owner,
            index: Arc::new(index),
        }
    }

    pub(crate) fn declaration(&self) -> DeclarationId {
        self.declaration
    }

    fn is_owned_by(&self, owner: u32) -> bool {
        self.owner == owner
    }

    pub(crate) fn resolve(&self, method: &str, path: &str) -> Option<i64> {
        let (index, path_exists) = self.index.resolve(method, path);
        match index {
            Some(index) => i64::try_from(index).ok(),
            None => Some(if path_exists { -2 } else { -1 }),
        }
    }

    pub(crate) fn route_count(&self) -> usize {
        self.index.route_count()
    }
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub enum RuntimeErrorKind {
    MissingFunction,
    MissingGlobal,
    MissingLocal,
    MissingValue,
    InvalidLiteral,
    InvalidControlFlow,
    LanguageThrow,
    InvalidEnumValue,
    InvalidOperand,
    InvalidIndex,
    DivisionByZero,
    InvalidExponent,
    ArgumentCount,
    RecursionLimit,
    AsyncExecutionNotImplemented,
    HostEventUnavailable,
    ExpectedTask,
    CyclicAwait,
    UnknownTask,
    TaskNotExternallySettleable,
    TaskNotExternallyRooted,
    TaskRootCountOverflow,
    ClosureNotExternallyRooted,
    ClosureRootCountOverflow,
    ArgumentTypeMismatch,
    InvalidCallableCast,
    InvalidValueCast,
    TaskArenaIdExhausted,
    ForeignCancellationScope,
    Cancelled,
    TaskResultTypeMismatch,
    CallResultTypeMismatch,
    UnsupportedHostValue,
    InvalidStructValue,
    InvalidHostStruct,
    MissingStructField,
    HostFailure(String),
    HostLinkFailure(String),
    InvalidHeapHandle,
    HeapHandleExhausted,
    NativeBackendCompile(String),
}

/// A language failure carries its value separately from engine diagnostics.
/// Clones of one failure refer to the same payload, including non-reflexive floats.
#[derive(Clone, Debug)]
pub(crate) struct ThrownValue(Arc<RuntimeValue>);

impl PartialEq for ThrownValue {
    fn eq(&self, other: &Self) -> bool {
        Arc::ptr_eq(&self.0, &other.0)
    }
}

impl Eq for ThrownValue {}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct RuntimeError {
    pub module: Option<ModuleId>,
    pub span: Option<Span>,
    pub kind: RuntimeErrorKind,
    pub(crate) thrown: Option<ThrownValue>,
}

impl RuntimeError {
    pub fn at(module: ModuleId, span: Span, kind: RuntimeErrorKind) -> Self {
        Self {
            module: Some(module),
            span: Some(span),
            kind,
            thrown: None,
        }
    }

    pub fn global(kind: RuntimeErrorKind) -> Self {
        Self {
            module: None,
            span: None,
            kind,
            thrown: None,
        }
    }

    fn language_throw(module: ModuleId, span: Span, value: RuntimeValue) -> Self {
        let mut error = Self::at(module, span, RuntimeErrorKind::LanguageThrow);
        error.thrown = Some(ThrownValue(Arc::new(value)));
        error
    }

    /// The thrown value is owned by this interpreter session. Managed values
    /// follow the same rooting rules as other runtime values returned to a host.
    pub fn thrown_value(&self) -> Option<&RuntimeValue> {
        self.thrown.as_ref().map(|value| value.0.as_ref())
    }
}

/// Host calls are explicit effects at the backend boundary. A host adapter
/// receives resolved identities, never source names.
pub trait HostFunctions {
    /// Configure source-derived process context after the resolver has
    /// canonicalized the entry path and before any host call can execute.
    fn configure_entry_source(&mut self, _entry_source: &std::path::Path) -> Result<(), String> {
        Ok(())
    }

    /// Validate every toolchain host ABI referenced by the checked program.
    /// The default host accepts source-only programs and rejects host imports.
    fn link(&mut self, modules: &[HostModule], _types: &TypeStore) -> Result<(), String> {
        if modules.is_empty() {
            Ok(())
        } else {
            Err("host runtime does not implement the required host modules".to_owned())
        }
    }

    fn call(
        &mut self,
        function: ResolvedValue,
        arguments: &[RuntimeValue],
        tasks: &mut HostCallContext<'_>,
    ) -> Result<RuntimeValue, String>;

    /// Wait for host I/O while an async entry is suspended. Implementations
    /// that create pending tasks return `Unavailable` only when they cannot
    /// produce future events; `TimedOut` permits the interpreter to observe
    /// cooperative cancellation without polling in a tight loop.
    fn wait_for_event(&mut self, _timeout: Duration) -> Result<HostEventPoll, String> {
        Ok(HostEventPoll::Unavailable)
    }

    /// Deliver a VJ callback result to the host event source that requested it.
    /// Both this call and callback invocation run on the interpreter owner;
    /// implementations must convert the result into owned host data before
    /// waking I/O workers.
    fn complete_callback(
        &mut self,
        _request: HostCallbackId,
        _outcome: Result<RuntimeValue, String>,
    ) -> Result<(), String> {
        Err("host runtime does not accept callback completions".to_owned())
    }
}

/// Stable identity for one outstanding host-to-VJ callback request.
#[derive(Clone, Copy, Debug, Eq, Hash, PartialEq)]
pub struct HostCallbackId(pub u64);

/// Opaque interpreter-owned registration for a callback retained by a host
/// service. Transport workers store and send this ID, never the closure value.
#[derive(Clone, Copy, Debug, Eq, Hash, PartialEq)]
pub struct HostCallbackHandle(pub u64);

/// A callback request produced by a host I/O owner. It carries only stable
/// request/registration IDs and owned host data across the thread boundary.
pub struct HostCallbackInvocation {
    pub request: HostCallbackId,
    pub callback: HostCallbackHandle,
    pub arguments: Vec<HostValue>,
}

/// Thread-safe host-owned data used to invoke a VJ callback. It deliberately
/// contains stable ABI keys and names instead of session-local type or heap
/// identities; the interpreter owner materializes it into runtime values.
#[derive(Clone, Debug, PartialEq)]
pub enum HostValue {
    Null,
    Boolean(bool),
    Integer(i64),
    Float(f64),
    String(Arc<str>),
    Bytes(Bytes),
    Array(Vec<HostValue>),
    Object(Vec<(String, HostValue)>),
    Struct {
        nominal: ExternalNominalType,
        fields: Vec<(String, HostValue)>,
    },
    Enum {
        nominal: ExternalNominalType,
        variant: String,
        payload: Vec<HostValue>,
    },
}

pub enum HostEvent {
    TaskCompletion(HostTaskCompletion),
    Callback(HostCallbackInvocation),
    CallbackRelease(HostCallbackHandle),
}

/// Completion event delivered from a host I/O owner to the interpreter owner.
/// The payload has no interpreter-local identities; the owner materializes it
/// against the pending task's declared result type before settlement.
pub struct HostTaskCompletion {
    pub task: TaskId,
    pub outcome: Result<HostValue, String>,
}

pub enum HostEventPoll {
    Event(HostEvent),
    TimedOut,
    Unavailable,
}

struct ScheduledCallback {
    handle: HostCallbackHandle,
    scope: Option<CancellationScope>,
    completion: Option<TaskId>,
}

#[derive(Default)]
struct CallbackQueues {
    external: VecDeque<ScheduledCallback>,
    next_tick: VecDeque<ScheduledCallback>,
}

/// Narrow capabilities passed to host calls for runtime-owned task handles
/// and retained closure roots.
pub struct HostCallContext<'tasks> {
    program: Option<&'tasks TypedCfgProgram>,
    tasks: &'tasks mut TaskArena,
    types: &'tasks TypeStore,
    heap: &'tasks ManagedHeap<RuntimeHeapObject>,
    closure_roots: &'tasks mut HashMap<HeapId, usize>,
    callbacks: &'tasks mut HashMap<HostCallbackHandle, RuntimeValue>,
    callback_queues: Option<&'tasks mut CallbackQueues>,
    created: Vec<TaskId>,
    cancellation_scope: Option<CancellationScope>,
    call_result_type: Option<TypeId>,
}

impl HostCallContext<'_> {
    pub(crate) fn task_is_ready(&self, task: TaskId) -> bool {
        self.tasks.get(task).is_some_and(|record| record.state.is_terminal())
    }

    pub(crate) fn enqueue_callback(
        &mut self,
        closure: &RuntimeValue,
        external: bool,
        wait: bool,
    ) -> Result<RuntimeValue, RuntimeError> {
        if self.callback_queues.is_none() {
            return Err(RuntimeError::global(RuntimeErrorKind::UnsupportedHostValue));
        }
        let handle = self.retain_callback(closure)?;
        let completion = if wait {
            match self.create_pending_task_for_call() {
                Ok(task) => Some(task),
                Err(error) => {
                    self.release_callback(handle)?;
                    return Err(error);
                }
            }
        } else {
            None
        };
        let work = ScheduledCallback {
            handle,
            scope: self.cancellation_scope.clone(),
            completion,
        };
        let queues = self.callback_queues.as_mut().unwrap();
        if external {
            queues.external.push_back(work);
        } else {
            queues.next_tick.push_back(work);
        }
        Ok(completion.map_or(RuntimeValue::Boolean(true), RuntimeValue::Task))
    }

    pub(crate) fn current_host_request(&self) -> Option<HostCallbackId> {
        self.cancellation_scope.as_ref()
            .filter(|scope| !scope.is_cancelled())
            .and_then(|scope| scope.state.request)
    }

    pub(crate) fn callable_name(&self, value: &RuntimeValue) -> &str {
        let Some(program) = self.program else { return "<fn>" };
        match value {
            RuntimeValue::Function(declaration) => program.diagnostic_function_name(*declaration),
            RuntimeValue::HostCallable(ResolvedValue::Module(ModuleBinding::HostFunction(id))) =>
                program.host_modules.get(id.module().index())
                    .and_then(|module| module.spec.functions.get(id.ordinal()))
                    .map(|function| function.name.as_str()),
            _ => None,
        }.unwrap_or("<fn>")
    }

    pub(crate) fn materialize_host_result(&self, value: &HostValue) -> Option<RuntimeValue> {
        let expected = self.call_result_type?;
        materialize_host_value(self.types, self.tasks, value, expected)
    }

    pub(crate) fn materialize_created_task_result(&self, task: TaskId, value: &HostValue) -> Option<RuntimeValue> {
        let expected = self.tasks.get(task)?.result_type;
        materialize_host_value(self.types, self.tasks, value, expected)
    }

    /// Resolve a stable host ABI type key to this program's nominal declaration.
    /// The returned identity is valid only for the owning interpreter session.
    pub fn external_nominal_declaration(
        &self,
        key: &crate::types::ExternalNominalType,
    ) -> Option<DeclarationId> {
        self.types.external_nominal_declaration(key)
    }

    /// Construct a nominal struct using its linked host ABI layout. Input order
    /// is irrelevant; the returned value follows the canonical layout order.
    pub fn external_struct_value(
        &self,
        key: &ExternalNominalType,
        values: &[(String, RuntimeValue)],
    ) -> Result<RuntimeValue, RuntimeError> {
        let type_id = self
            .types
            .external_nominal_type_id(key)
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidHostStruct))?;
        let declaration = self
            .types
            .external_nominal_declaration(key)
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidHostStruct))?;
        let arguments = match self.types.get(type_id) {
            Ok(TypeKind::Nominal {
                declaration: actual,
                arguments,
            }) if *actual == declaration => arguments,
            _ => return Err(RuntimeError::global(RuntimeErrorKind::InvalidHostStruct)),
        };
        let fields = match self.types.external_nominal_layout(key) {
            Some(ExternalNominalLayout::Struct(fields)) => fields,
            _ => return Err(RuntimeError::global(RuntimeErrorKind::InvalidHostStruct)),
        };
        if values.len() != fields.len() {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidHostStruct));
        }
        let mut canonical = Vec::with_capacity(fields.len());
        for field in fields {
            let mut matches = values.iter().filter(|(name, _)| name == &field.name);
            let Some((_, value)) = matches.next() else {
                return Err(RuntimeError::global(RuntimeErrorKind::InvalidHostStruct));
            };
            if matches.next().is_some()
                || !runtime_value_matches_type(self.types, self.tasks, value, field.ty)
            {
                return Err(RuntimeError::global(RuntimeErrorKind::InvalidHostStruct));
            }
            canonical.push((field.name.clone(), value.clone()));
        }
        Ok(RuntimeValue::Struct {
            declaration,
            type_arguments: shared_type_arguments(arguments),
            fields: Arc::from(canonical),
        })
    }

    pub(crate) fn http_route_index_value(
        &self,
        key: &ExternalNominalType,
        index: crate::http_route_index::HttpRouteIndex,
    ) -> Result<RuntimeValue, RuntimeError> {
        let declaration = self
            .types
            .external_nominal_declaration(key)
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidHostStruct))?;
        Ok(RuntimeValue::HttpRouteIndex(HttpRouteIndexValue::new(
            declaration,
            self.tasks.id,
            index,
        )))
    }

    pub(crate) fn owns_http_route_index(&self, index: &HttpRouteIndexValue) -> bool {
        index.is_owned_by(self.tasks.id)
    }

    /// Register a closure retained by a host callback or route table. Pair
    /// each successful call with `release_closure` when the host drops it.
    pub fn retain_closure(&mut self, closure: &RuntimeValue) -> Result<(), RuntimeError> {
        retain_external_closure(self.heap, self.closure_roots, closure)
    }

    /// Release one closure root registered by this host context or by the
    /// interpreter owner. Unbalanced release is reported.
    pub fn release_closure(&mut self, closure: &RuntimeValue) -> Result<(), RuntimeError> {
        release_external_closure(self.closure_roots, closure)
    }

    /// Retain a callback for host service events and return a transport-safe
    /// identifier. The service must emit `CallbackRelease` when it is done.
    pub fn retain_callback(
        &mut self,
        closure: &RuntimeValue,
    ) -> Result<HostCallbackHandle, RuntimeError> {
        let id = NEXT_HOST_CALLBACK_HANDLE
            .fetch_update(Ordering::Relaxed, Ordering::Relaxed, |current| {
                current.checked_add(1)
            })
            .map_err(|_| RuntimeError::global(RuntimeErrorKind::ClosureRootCountOverflow))?;
        if matches!(closure, RuntimeValue::Closure(_)) {
            retain_external_closure(self.heap, self.closure_roots, closure)?;
        } else if !matches!(closure, RuntimeValue::Function(_)) {
            return Err(RuntimeError::global(RuntimeErrorKind::UnsupportedHostValue));
        }
        let handle = HostCallbackHandle(id);
        self.callbacks.insert(handle, closure.clone());
        Ok(handle)
    }

    pub fn release_callback(&mut self, callback: HostCallbackHandle) -> Result<(), RuntimeError> {
        let closure = self
            .callbacks
            .remove(&callback)
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::ClosureNotExternallyRooted))?;
        if matches!(closure, RuntimeValue::Closure(_)) {
            release_external_closure(self.closure_roots, &closure)
        } else if matches!(closure, RuntimeValue::Function(_)) {
            Ok(())
        } else {
            Err(RuntimeError::global(RuntimeErrorKind::UnsupportedHostValue))
        }
    }

    pub fn create_pending_task(&mut self, result_type: TypeId) -> Result<TaskId, RuntimeError> {
        if self.types.get(result_type).is_err() {
            return Err(RuntimeError::global(
                RuntimeErrorKind::TaskResultTypeMismatch,
            ));
        }
        let id = self.tasks.insert(RuntimeTask {
            function: None,
            result_type,
            continuation: None,
            state: RuntimeTaskState::Pending,
            waiting_on: None,
            waiters: Vec::new(),
            cancellation_scope: self.cancellation_scope.clone(),
        });
        self.created.push(id);
        Ok(id)
    }

    /// Create the pending task returned by this host call. Its result type is
    /// derived from the checked call signature instead of being supplied by
    /// the host adapter.
    pub fn create_pending_task_for_call(&mut self) -> Result<TaskId, RuntimeError> {
        let result_type = match self
            .call_result_type
            .and_then(|type_id| self.types.get(type_id).ok())
        {
            Some(TypeKind::Task(result_type)) => *result_type,
            _ => {
                return Err(RuntimeError::global(
                    RuntimeErrorKind::TaskResultTypeMismatch,
                ));
            }
        };
        self.create_pending_task(result_type)
    }

    /// Settle a task created by this host call before returning. Deferred host
    /// completions use `Interpreter::settle_task` on the owning thread.
    pub fn settle_created_task(
        &mut self,
        task: TaskId,
        outcome: Result<RuntimeValue, RuntimeError>,
    ) -> Result<(), RuntimeError> {
        if !self.created.contains(&task) {
            return Err(RuntimeError::global(RuntimeErrorKind::UnknownTask));
        }
        if !matches!(
            self.tasks.get(task).map(|task| &task.state),
            Some(RuntimeTaskState::Pending)
        ) {
            return Err(RuntimeError::global(
                RuntimeErrorKind::TaskNotExternallySettleable,
            ));
        }
        let result_type = self
            .tasks
            .get(task)
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::UnknownTask))?
            .result_type;
        let cancelled = self
            .cancellation_scope
            .as_ref()
            .is_some_and(CancellationScope::is_cancelled);
        let outcome = if cancelled {
            Err(RuntimeError::global(RuntimeErrorKind::Cancelled))
        } else {
            outcome
        };
        if let Ok(value) = &outcome
            && !runtime_value_matches_type(self.types, self.tasks, value, result_type)
        {
            return Err(RuntimeError::global(
                RuntimeErrorKind::TaskResultTypeMismatch,
            ));
        }
        self.tasks.get_mut(task).unwrap().state = match outcome {
            Ok(value) if !cancelled => RuntimeTaskState::Fulfilled(value),
            Ok(_) => RuntimeTaskState::Failed(RuntimeError::global(RuntimeErrorKind::Cancelled)),
            Err(error) if !cancelled => RuntimeTaskState::Failed(error),
            Err(_) => RuntimeTaskState::Failed(RuntimeError::global(RuntimeErrorKind::Cancelled)),
        };
        Ok(())
    }

    /// Keep a terminal task alive while the host retains its handle outside
    /// VJ values. Pending tasks already root themselves until settlement.
    pub fn retain_task(&mut self, task: TaskId) -> Result<(), RuntimeError> {
        self.tasks.retain_external(task)
    }

    /// Release one host-owned root previously registered with `retain_task`.
    pub fn release_task(&mut self, task: TaskId) -> Result<(), RuntimeError> {
        self.tasks.release_external(task)
    }

    /// Acknowledge a VJ task handle after its task has settled. Active tasks
    /// cannot be closed through this capability; callers should cancel their
    /// owning scope and await the resulting terminal state first. The handle
    /// is deliberately not released here: task values are copyable aliases,
    /// and an alias or an await continuation may still need the terminal
    /// result. The unified runtime collector reclaims the task once no root
    /// remains.
    pub fn close_terminal_task(&mut self, task: TaskId) -> bool {
        self.tasks.close_terminal(task)
    }

    /// Return the current scope so asynchronous host work can observe
    /// cancellation and release its own resources.
    pub fn cancellation_scope(&self) -> Option<CancellationScope> {
        self.cancellation_scope.clone()
    }
}

/// Execute fully checked CFG with a single owner for globals, call state,
/// scheduler tasks, and managed closure environments.
pub struct Interpreter<'program, 'host> {
    program: &'program TypedCfgProgram,
    #[cfg(not(feature = "solution-native-baseline"))]
    state: ExecutionState<'program>,
    #[cfg(feature = "solution-native-baseline")]
    state: InterpreterState<'program, 'host>,
    host: &'host mut dyn HostFunctions,
    debugger: Option<crate::debugger::Debugger>,
    #[cfg(feature = "solution-tiered-jit")]
    tiered_profiles: HashMap<DeclarationId, TieredCallProfile>,
    #[cfg(feature = "solution-tiered-jit")]
    tiered_code: HashMap<DeclarationId, crate::native_baseline::NativeCompiledFunction>,
    #[cfg(feature = "solution-tiered-jit")]
    tiered_rejected: HashSet<DeclarationId>,
}

#[cfg(feature = "solution-native-baseline")]
enum InterpreterState<'program, 'owner> {
    Owned(Box<ExecutionState<'program>>),
    Borrowed(&'owner mut ExecutionState<'program>),
}

#[cfg(feature = "solution-native-baseline")]
impl<'program> std::ops::Deref for InterpreterState<'program, '_> {
    type Target = ExecutionState<'program>;

    fn deref(&self) -> &Self::Target {
        match self {
            Self::Owned(state) => state,
            Self::Borrowed(state) => state,
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
impl std::ops::DerefMut for InterpreterState<'_, '_> {
    fn deref_mut(&mut self) -> &mut Self::Target {
        match self {
            Self::Owned(state) => state,
            Self::Borrowed(state) => state,
        }
    }
}

#[cfg(feature = "solution-tiered-jit")]
#[derive(Default)]
struct TieredCallProfile {
    calls: u32,
}

/// Mutable runtime ownership shared by execution backends. Keeping tasks,
/// globals, heap roots, and parked frames in one object lets native code call
/// runtime helpers without inventing a second scheduler or collector.
pub(crate) struct ExecutionState<'program> {
    program: &'program TypedCfgProgram,
    methods: HashMap<MethodDeclarationId, &'program TypedCfgFunction>,
    functions: HashMap<DeclarationId, &'program TypedCfgFunction>,
    closures: HashMap<ClosureCodeId, &'program TypedCfgFunction>,
    heap: ManagedHeap<RuntimeHeapObject>,
    next_heap_collection_at: usize,
    runtime_graph_workspace: RuntimeGraphMarkWorkspace,
    #[cfg(test)]
    runtime_heap_collections: usize,
    #[cfg(test)]
    runtime_heap_objects_reclaimed: usize,
    globals: HashMap<DeclarationId, RuntimeValue>,
    external_closure_roots: HashMap<HeapId, usize>,
    callbacks: HashMap<HostCallbackHandle, RuntimeValue>,
    call_depth: usize,
    initialization: InitializationState,
    tasks: TaskArena,
    ready: VecDeque<TaskId>,
    callback_queues: CallbackQueues,
    #[cfg(feature = "solution-native-baseline")]
    native_inline_depth: usize,
    callback_task_settlements: Option<VecDeque<TaskId>>,
    scheduler_running: bool,
    suspension_liveness: Arc<SuspensionLivenessIndex>,
    active_cancellation_scope: Option<CancellationScope>,
    active_callers: Vec<ActiveCaller<'program>>,
    recycled_frames: RefCell<RecycledFramePool>,
    #[cfg(feature = "solution-native-baseline")]
    native_task_entries: HashMap<DeclarationId, crate::native_baseline::NativeTaskEntry>,
    #[cfg(feature = "solution-native-baseline")]
    native_function_entries: HashMap<DeclarationId, usize>,
    #[cfg(feature = "solution-native-baseline")]
    native_invocation_counts: HashMap<DeclarationId, u32>,
    #[cfg(feature = "solution-native-baseline")]
    native_compilation_owners: Vec<crate::native_baseline::NativeCompilationOwner>,
    #[cfg(feature = "solution-native-baseline")]
    native_activation_pool: crate::native_baseline::NativeActivationPool,
    #[cfg(feature = "solution-native-baseline")]
    native_type_arena: u64,
    #[cfg(feature = "solution-native-baseline")]
    native_type_tags: Vec<Option<u32>>,
    #[cfg(feature = "solution-native-baseline")]
    native_array_kinds: Vec<Option<crate::native_baseline::NativeArrayKinds>>,
    #[cfg(any(feature = "solution-native-baseline",))]
    native_values: crate::native_values::NativeValueStore,
    #[cfg(feature = "solution-native-baseline")]
    native_string_literal_handles: Vec<Option<crate::native_abi::VjValue>>,
    #[cfg(any(feature = "solution-native-baseline",))]
    active_native_roots: Vec<Vec<crate::native_abi::VjValue>>,
    #[cfg(feature = "execution-diagnostics")]
    diagnostics: ExecutionDiagnostics,
}

/// Diagnostics compiled only into explicit diagnostic builds. Timings include
/// instrumentation overhead and are for path attribution, not benchmark scores.
#[cfg(feature = "execution-diagnostics")]
#[derive(Clone, Debug, Default)]
struct ExecutionDiagnostics {
    http_callbacks: u64,
    http_completions: u64,
    cfg_instructions: u64,
    cfg_terminators: u64,
    cfg_calls: u64,
    task_advances: u64,
    task_suspensions: u64,
    native_task_advances: u64,
    native_task_steps: u64,
    native_task_initial_steps: u64,
    native_task_resume_steps: u64,
    native_task_suspensions: u64,
    native_task_inline_resumes: u64,
    native_task_returns: u64,
    native_task_creates: u64,
    native_cold_task_creates: u64,
    native_cold_sync_task_creates: u64,
    native_direct_compile_misses: u64,
    native_deferred_task_creates: u64,
    native_deferred_task_create_cpu_ns: u128,
    native_task_create_boundary_ns: u128,
    native_task_argument_decode_ns: u128,
    native_task_activation_setup_ns: u128,
    native_task_record_insert_ns: u128,
    native_task_initial_execution_ns: u128,
    native_task_safepoint_cleanup_ns: u128,
    native_task_result_encode_ns: u128,
    native_task_step_ns: u128,
    native_task_initial_step_ns: u128,
    native_task_resume_step_ns: u128,
    native_code_invoke_ns: u128,
    native_task_step_stack: Vec<NativeTaskStepTimer>,
    native_task_function_times: HashMap<CfgFunctionIdentity, NativeTaskFunctionTime>,
    native_struct_field_sites: HashMap<(CfgFunctionIdentity, u32, u32, u32, u32, String), u64>,
    native_async_call_edges: HashMap<(CfgFunctionIdentity, CfgFunctionIdentity), u64>,
    interpreted_async_child_edges: HashMap<(CfgFunctionIdentity, CfgFunctionIdentity), u64>,
    interpreted_async_child_setup_cpu_ns: u128,
    active_native_function: Option<CfgFunctionIdentity>,
    native_host_adapter_calls: u64,
    native_host_decode_ns: u128,
    native_host_decode_sites: HashMap<(u32, u32), NativeHostDecodeSiteStats>,
    native_host_encode_ns: u128,
    host_calls: u64,
    host_call_ns: u128,
    host_call_sites: HashMap<(usize, usize), u64>,
    host_call_site_ns: HashMap<(usize, usize), u128>,
    native_value_sweeps: u64,
    native_value_sweep_ns: u128,
    native_value_runtime_gc_sweeps: u64,
    native_value_sweep_roots_total: u128,
    native_value_sweep_roots_min: Option<usize>,
    native_value_sweep_roots_max: usize,
    native_value_sweep_tasks_total: u128,
    native_value_sweep_tasks_min: Option<usize>,
    native_value_sweep_tasks_max: usize,
    native_heap_decode_sites: RefCell<HashMap<&'static str, NativeHeapDecodeSiteStats>>,
    #[cfg(feature = "solution-tiered-jit")]
    tiered_eligible_calls: u64,
    #[cfg(feature = "solution-tiered-jit")]
    tiered_compile_attempts: u64,
    #[cfg(feature = "solution-tiered-jit")]
    tiered_compile_successes: u64,
    #[cfg(feature = "solution-tiered-jit")]
    tiered_compile_rejections: u64,
    #[cfg(feature = "solution-tiered-jit")]
    tiered_native_calls: u64,
}

#[cfg(feature = "execution-diagnostics")]
pub(crate) fn diagnostic_thread_cpu_now() -> cpu_time::ThreadTime {
    cpu_time::ThreadTime::try_now().expect("diagnostic thread CPU clock is unavailable")
}

#[cfg(feature = "execution-diagnostics")]
pub(crate) fn diagnostic_thread_cpu_elapsed_ns(start: cpu_time::ThreadTime) -> u128 {
    diagnostic_thread_cpu_now().duration_since(start).as_nanos()
}

#[cfg(feature = "execution-diagnostics")]
pub(crate) fn native_runtime_trace_enabled() -> bool {
    static ENABLED: std::sync::OnceLock<bool> = std::sync::OnceLock::new();
    *ENABLED.get_or_init(|| std::env::var_os("VJ_NATIVE_RUNTIME_TRACE").is_some())
}

#[cfg(feature = "execution-diagnostics")]
fn native_sweep_summary_enabled() -> bool {
    static ENABLED: std::sync::OnceLock<bool> = std::sync::OnceLock::new();
    *ENABLED.get_or_init(|| std::env::var("VJ_NATIVE_SWEEP_SUMMARY").as_deref() == Ok("1"))
}

#[cfg(feature = "execution-diagnostics")]
#[derive(Clone, Debug, Default)]
struct NativeTaskFunctionTime {
    steps: u64,
    elapsed_ns: u128,
    exclusive_elapsed_ns: u128,
    initial_steps: u64,
    initial_elapsed_ns: u128,
    initial_exclusive_elapsed_ns: u128,
    resume_steps: u64,
    resume_elapsed_ns: u128,
    resume_exclusive_elapsed_ns: u128,
    native_host_calls: u64,
    native_host_decode_ns: u128,
    native_host_encode_ns: u128,
    host_calls: u64,
    host_ns: u128,
    native_value_sweeps: u64,
    native_value_sweep_ns: u128,
    native_helpers: HashMap<&'static str, NativeHelperTime>,
}

#[cfg(feature = "execution-diagnostics")]
#[derive(Clone, Debug)]
struct NativeTaskStepTimer {
    started: std::time::Instant,
    nested_elapsed_ns: u128,
}

#[cfg(feature = "execution-diagnostics")]
#[derive(Clone, Copy, Debug, Default)]
pub(crate) struct NativeTaskCreationTimes {
    pub(crate) argument_decode_ns: u128,
    pub(crate) activation_setup_ns: u128,
    pub(crate) record_insert_ns: u128,
    pub(crate) initial_execution_ns: u128,
    pub(crate) safepoint_cleanup_ns: u128,
    pub(crate) result_encode_ns: u128,
}

#[cfg(feature = "execution-diagnostics")]
#[derive(Clone, Copy, Debug, Default)]
struct NativeHelperTime {
    calls: u64,
    sampled_calls: u64,
    sampled_elapsed_ns: u128,
}

#[cfg(feature = "execution-diagnostics")]
#[derive(Clone, Copy, Debug, Default)]
struct NativeHeapDecodeSiteStats {
    calls: u64,
    sampled_calls: u64,
    total_ns: u128,
    normalize_ns: u128,
    struct_probe_ns: u128,
    struct_materialize_ns: u128,
    array_probe_ns: u128,
    array_materialize_ns: u128,
    runtime_lookup_ns: u128,
    struct_hits: u64,
    array_hits: u64,
    runtime_hits: u64,
}

#[cfg(feature = "execution-diagnostics")]
#[derive(Clone, Copy, Debug, Default)]
struct NativeHostDecodeSiteStats {
    calls: u64,
    arguments: u64,
    heap_handle_arguments: u64,
    sampled_calls: u64,
    sampled_cpu_ns: u128,
}

#[cfg(feature = "execution-diagnostics")]
impl NativeHostDecodeSiteStats {
    fn record_call(&mut self, arguments: &[crate::native_abi::VjValue]) -> bool {
        self.calls += 1;
        self.arguments += arguments.len() as u64;
        self.heap_handle_arguments += arguments
            .iter()
            .filter(|value| value.tag == crate::native_abi::VJ_VALUE_HEAP_HANDLE)
            .count() as u64;
        self.calls % 64 == 0
    }

    fn record_sample(&mut self, elapsed_ns: u128) {
        self.sampled_calls += 1;
        self.sampled_cpu_ns += elapsed_ns;
    }
}

#[cfg(all(test, feature = "execution-diagnostics"))]
mod native_host_decode_site_tests {
    use super::*;

    #[test]
    fn host_decode_site_counts_heap_arguments_and_samples_each_64th_call() {
        crate::isolate_test!(
            host_decode_site_counts_heap_arguments_and_samples_each_64th_call,
            __isolated_body_host_decode_site_counts_heap_arguments_and_samples_each_64th_call
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_host_decode_site_counts_heap_arguments_and_samples_each_64th_call() {
        let heap = crate::native_abi::VjValue {
            tag: crate::native_abi::VJ_VALUE_HEAP_HANDLE,
            auxiliary: 1,
            payload: 1,
        };
        let scalar = crate::native_abi::VjValue::null();
        let mut stats = NativeHostDecodeSiteStats::default();

        for _ in 0..63 {
            assert!(!stats.record_call(&[heap, scalar]));
        }
        assert!(stats.record_call(&[heap, scalar]));
        stats.record_sample(123);

        assert_eq!(stats.calls, 64);
        assert_eq!(stats.arguments, 128);
        assert_eq!(stats.heap_handle_arguments, 64);
        assert_eq!(stats.sampled_calls, 1);
        assert_eq!(stats.sampled_cpu_ns, 123);
    }
}

#[cfg(feature = "execution-diagnostics")]
impl Drop for Interpreter<'_, '_> {
    fn drop(&mut self) {
        #[cfg(feature = "solution-native-baseline")]
        if matches!(self.state, InterpreterState::Borrowed(_)) {
            return;
        }
        let counters = &self.state.diagnostics;
        if counters.http_callbacks == 0 && counters.native_task_creates == 0 {
            return;
        }
        if counters.native_cold_task_creates != 0 {
            eprintln!(
                "[VJ_NATIVE_COLD_TASKS_FINAL] creates={} synchronous={}",
                counters.native_cold_task_creates, counters.native_cold_sync_task_creates
            );
        }
        eprintln!(
            "[VJ_NATIVE_DIRECT_COMPILE_MISSES_FINAL] count={}",
            counters.native_direct_compile_misses
        );
        eprintln!(
            "[VJ_EXECUTION_DIAGNOSTICS_FINAL] callbacks={} completions={} interpreted_cfg_calls={} task_advances={} task_suspensions={} native_task_advances={} native_task_steps={} native_task_initial_steps={} native_task_resume_steps={} native_task_step_ns={} native_task_initial_step_ns={} native_task_resume_step_ns={} native_code_invoke_ns={} native_task_suspensions={} native_task_inline_resumes={} native_task_returns={} native_task_creates={} native_task_create_boundary_ns={} native_task_argument_decode_ns={} native_task_activation_setup_ns={} native_task_record_insert_ns={} native_task_initial_execution_ns={} native_task_safepoint_cleanup_ns={} native_task_result_encode_ns={} native_deferred_task_creates={} native_deferred_task_create_cpu_ns={} interpreted_async_child_setup_cpu_ns={} native_host_adapter_calls={} native_host_decode_ns={} native_host_encode_ns={} host_calls={} host_call_ns={} native_value_sweeps={} native_value_sweep_ns={} native_value_runtime_gc_sweeps={}",
            counters.http_callbacks,
            counters.http_completions,
            counters.cfg_calls,
            counters.task_advances,
            counters.task_suspensions,
            counters.native_task_advances,
            counters.native_task_steps,
            counters.native_task_initial_steps,
            counters.native_task_resume_steps,
            counters.native_task_step_ns,
            counters.native_task_initial_step_ns,
            counters.native_task_resume_step_ns,
            counters.native_code_invoke_ns,
            counters.native_task_suspensions,
            counters.native_task_inline_resumes,
            counters.native_task_returns,
            counters.native_task_creates,
            counters.native_task_create_boundary_ns,
            counters.native_task_argument_decode_ns,
            counters.native_task_activation_setup_ns,
            counters.native_task_record_insert_ns,
            counters.native_task_initial_execution_ns,
            counters.native_task_safepoint_cleanup_ns,
            counters.native_task_result_encode_ns,
            counters.native_deferred_task_creates,
            counters.native_deferred_task_create_cpu_ns,
            counters.interpreted_async_child_setup_cpu_ns,
            counters.native_host_adapter_calls,
            counters.native_host_decode_ns,
            counters.native_host_encode_ns,
            counters.host_calls,
            counters.host_call_ns,
            counters.native_value_sweeps,
            counters.native_value_sweep_ns,
            counters.native_value_runtime_gc_sweeps,
        );
        if native_sweep_summary_enabled() {
            eprintln!(
                "[VJ_NATIVE_SWEEP_SUMMARY] sweeps={} roots_total={} roots_min={} roots_max={} tasks_total={} tasks_min={} tasks_max={}",
                counters.native_value_sweeps,
                counters.native_value_sweep_roots_total,
                counters.native_value_sweep_roots_min.unwrap_or(0),
                counters.native_value_sweep_roots_max,
                counters.native_value_sweep_tasks_total,
                counters.native_value_sweep_tasks_min.unwrap_or(0),
                counters.native_value_sweep_tasks_max,
            );
        }
        let identity_label = |function: CfgFunctionIdentity| match function {
            CfgFunctionIdentity::Declaration(declaration) => (
                format!(
                    "decl:{}:{}",
                    declaration.module.index(),
                    declaration.item_index
                ),
                self.program
                    .diagnostic_function_name(declaration)
                    .unwrap_or("unknown")
                    .replace(' ', "_"),
            ),
            CfgFunctionIdentity::Method(method) => (
                format!("method:{}:{}:{}", method.module.index(), method.impl_item_index, method.method_index),
                self.state.methods.get(&method).and_then(|function| function.method_name.as_deref()).unwrap_or("unknown").to_owned(),
            ),
            CfgFunctionIdentity::Closure(closure) => (
                format!(
                    "closure:{}:{}:{}",
                    closure.module.index(),
                    closure.span.start,
                    closure.span.end
                ),
                "closure".to_owned(),
            ),
        };
        #[cfg(feature = "solution-native-baseline")]
        {
            let mut native_allocations = self
                .state
                .native_values
                .diagnostic_allocation_counts()
                .into_iter()
                .map(|(kind, origin, owner, count)| {
                    let (owner, name) = owner
                        .map(identity_label)
                        .unwrap_or_else(|| ("unowned".to_owned(), "unowned".to_owned()));
                    format!(
                        "kind={kind} origin={origin} owner={owner} owner_name={name} count={count}"
                    )
                })
                .collect::<Vec<_>>();
            native_allocations.sort();
            for allocation in native_allocations {
                eprintln!("[VJ_NATIVE_VALUE_ALLOCATION_FINAL] {allocation}");
            }
        }
        let mut edges = counters
            .native_async_call_edges
            .iter()
            .map(|((caller, callee), creates)| {
                let (caller, caller_name) = identity_label(*caller);
                let (callee, callee_name) = identity_label(*callee);
                format!("caller={caller} caller_name={caller_name} callee={callee} callee_name={callee_name} creates={creates}")
            })
            .collect::<Vec<_>>();
        edges.sort();
        for edge in edges {
            eprintln!("[VJ_NATIVE_ASYNC_CALL_EDGE_FINAL] {edge}");
        }
        let mut interpreted_edges = counters
            .interpreted_async_child_edges
            .iter()
            .map(|((caller, callee), calls)| {
                let (caller, caller_name) = identity_label(*caller);
                let (callee, callee_name) = identity_label(*callee);
                format!("caller={caller} caller_name={caller_name} callee={callee} callee_name={callee_name} calls={calls}")
            })
            .collect::<Vec<_>>();
        interpreted_edges.sort();
        for edge in interpreted_edges {
            eprintln!("[VJ_INTERPRETED_ASYNC_CALL_EDGE_FINAL] {edge}");
        }
        let mut function_times = counters
            .native_task_function_times
            .iter()
            .map(|(function, timing)| {
                let (identity, name) = identity_label(*function);
                format!("identity={identity} name={name} steps={} elapsed_ns={} exclusive_elapsed_ns={} initial_steps={} initial_elapsed_ns={} initial_exclusive_elapsed_ns={} resume_steps={} resume_elapsed_ns={} resume_exclusive_elapsed_ns={} native_host_calls={} host_calls={} native_value_sweeps={} native_value_sweep_ns={}",
                    timing.steps, timing.elapsed_ns, timing.exclusive_elapsed_ns,
                    timing.initial_steps, timing.initial_elapsed_ns, timing.initial_exclusive_elapsed_ns,
                    timing.resume_steps, timing.resume_elapsed_ns, timing.resume_exclusive_elapsed_ns,
                    timing.native_host_calls, timing.host_calls, timing.native_value_sweeps,
                    timing.native_value_sweep_ns)
            })
            .collect::<Vec<_>>();
        function_times.sort();
        for timing in function_times {
            eprintln!("[VJ_NATIVE_TASK_FUNCTION_TIME_FINAL] {timing}");
        }
        let mut struct_field_sites = counters
            .native_struct_field_sites
            .iter()
            .map(|((function, module, item, type_index, field_index, field_name), calls)| {
                let (identity, name) = identity_label(*function);
                format!("identity={identity} name={name} module={module} item={item} type={type_index} field={field_index} field_name={field_name} calls={calls}")
            })
            .collect::<Vec<_>>();
        struct_field_sites.sort();
        for site in struct_field_sites {
            eprintln!("[VJ_NATIVE_STRUCT_FIELD_SITE_FINAL] {site}");
        }
        let mut helper_times = counters
            .native_task_function_times
            .iter()
            .flat_map(|(function, timing)| {
                let (identity, name) = identity_label(*function);
                timing.native_helpers.iter().map(move |(helper, sample)| {
                    format!(
                        "identity={identity} name={name} helper={helper} calls={} sampled_calls={} sampled_elapsed_ns={}",
                        sample.calls, sample.sampled_calls, sample.sampled_elapsed_ns
                    )
                })
            })
            .collect::<Vec<_>>();
        helper_times.sort();
        for timing in helper_times {
            eprintln!("[VJ_NATIVE_TASK_HELPER_FINAL] {timing}");
        }
        let mut native_heap_decode_sites = counters
            .native_heap_decode_sites
            .borrow()
            .iter()
            .map(|(site, stats)| {
                format!(
                    "site={site} calls={} sampled_calls={} sampled_cpu_ns={} sampled_normalize_cpu_ns={} sampled_struct_probe_cpu_ns={} sampled_struct_materialize_cpu_ns={} sampled_array_probe_cpu_ns={} sampled_array_materialize_cpu_ns={} sampled_runtime_lookup_cpu_ns={} struct_hits={} array_hits={} runtime_hits={}",
                    stats.calls,
                    stats.sampled_calls,
                    stats.total_ns,
                    stats.normalize_ns,
                    stats.struct_probe_ns,
                    stats.struct_materialize_ns,
                    stats.array_probe_ns,
                    stats.array_materialize_ns,
                    stats.runtime_lookup_ns,
                    stats.struct_hits,
                    stats.array_hits,
                    stats.runtime_hits,
                )
            })
            .collect::<Vec<_>>();
        native_heap_decode_sites.sort();
        for site in native_heap_decode_sites {
            eprintln!("[VJ_NATIVE_HEAP_DECODE_SITE_FINAL] {site}");
        }
        let mut native_host_decode_sites = counters
            .native_host_decode_sites
            .iter()
            .map(|((module_index, ordinal), stats)| {
                let site = if *module_index == u32::MAX {
                    format!("prelude.{ordinal}")
                } else {
                    self.program
                        .host_modules
                        .iter()
                        .find(|module| module.id.index() == *module_index as usize)
                        .and_then(|module| {
                            module
                                .spec
                                .functions
                                .get(*ordinal as usize)
                                .map(|function| format!("{}.{}", module.spec.key.name, function.name))
                        })
                        .unwrap_or_else(|| "unknown".to_owned())
                };
                format!(
                    "site={site} module={module_index} ordinal={ordinal} calls={} arguments={} heap_handle_arguments={} sampled_calls={} sampled_cpu_ns={}",
                    stats.calls,
                    stats.arguments,
                    stats.heap_handle_arguments,
                    stats.sampled_calls,
                    stats.sampled_cpu_ns,
                )
            })
            .collect::<Vec<_>>();
        native_host_decode_sites.sort();
        for site in native_host_decode_sites {
            eprintln!("[VJ_NATIVE_HOST_DECODE_SITE_FINAL] {site}");
        }
    }
}

impl<'program> ExecutionState<'program> {
    /// Create the execution-owned runtime state shared by interpreter and
    /// native backends. Keeping this constructor outside `Interpreter::new`
    /// prevents alternate execution engines from creating a second heap,
    /// scheduler, or callback registry for one checked program.
    pub(crate) fn new(program: &'program TypedCfgProgram) -> Result<Self, RuntimeError> {
        let functions = program
            .modules
            .iter()
            .flat_map(|module| &module.functions)
            .filter(|function| function.method.is_none())
            .filter_map(|function| function.declaration.map(|id| (id, function)))
            .collect();
        let methods = program.modules.iter().flat_map(|module| &module.functions)
            .filter_map(|function| function.method.map(|id| (id, function)))
            .collect();
        let closures = program
            .modules
            .iter()
            .flat_map(|module| &module.closures)
            .filter_map(|closure| closure.closure_code.map(|id| (id, closure)))
            .collect();
        let suspension_liveness = program
            .suspension_liveness_index()
            .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidControlFlow))?;
        Ok(Self {
            program,
            functions,
            methods,
            closures,
            heap: ManagedHeap::new().map_err(heap_error)?,
            next_heap_collection_at: 1024,
            runtime_graph_workspace: RuntimeGraphMarkWorkspace::default(),
            #[cfg(test)]
            runtime_heap_collections: 0,
            #[cfg(test)]
            runtime_heap_objects_reclaimed: 0,
            globals: HashMap::new(),
            external_closure_roots: HashMap::new(),
            callbacks: HashMap::new(),
            call_depth: 0,
            initialization: InitializationState::Uninitialized,
            tasks: TaskArena::new()?,
            ready: VecDeque::new(),
            callback_queues: CallbackQueues::default(),
            #[cfg(feature = "solution-native-baseline")]
            native_inline_depth: 0,
            callback_task_settlements: None,
            scheduler_running: false,
            suspension_liveness,
            active_cancellation_scope: None,
            active_callers: Vec::new(),
            recycled_frames: RefCell::new(RecycledFramePool::default()),
            #[cfg(feature = "solution-native-baseline")]
            native_task_entries: HashMap::new(),
            #[cfg(feature = "solution-native-baseline")]
            native_function_entries: HashMap::new(),
            #[cfg(feature = "solution-native-baseline")]
            native_invocation_counts: HashMap::new(),
            #[cfg(feature = "solution-native-baseline")]
            native_compilation_owners: Vec::new(),
            #[cfg(feature = "solution-native-baseline")]
            native_activation_pool: crate::native_baseline::NativeActivationPool::default(),
            #[cfg(feature = "solution-native-baseline")]
            native_type_arena: 0,
            #[cfg(feature = "solution-native-baseline")]
            native_type_tags: Vec::new(),
            #[cfg(feature = "solution-native-baseline")]
            native_array_kinds: Vec::new(),
            #[cfg(any(feature = "solution-native-baseline",))]
            native_values: crate::native_values::NativeValueStore::new().map_err(|_| {
                RuntimeError::global(RuntimeErrorKind::NativeBackendCompile(
                    "native runtime-value arena identity exhausted".to_owned(),
                ))
            })?,
            #[cfg(feature = "solution-native-baseline")]
            native_string_literal_handles: vec![None; program.string_literal_count()],
            #[cfg(any(feature = "solution-native-baseline",))]
            active_native_roots: Vec::new(),
            #[cfg(feature = "execution-diagnostics")]
            diagnostics: ExecutionDiagnostics::default(),
        })
    }

    pub(crate) fn function(
        &self,
        declaration: &DeclarationId,
    ) -> Option<&'program TypedCfgFunction> {
        self.functions.get(declaration).copied()
    }

    fn function_by_identity(&self, identity: CfgFunctionIdentity) -> Option<&'program TypedCfgFunction> {
        match identity {
            CfgFunctionIdentity::Declaration(declaration) => self.function(&declaration),
            CfgFunctionIdentity::Method(method) => self.methods.get(&method).copied(),
            CfgFunctionIdentity::Closure(closure) => self.closure_function(&closure),
        }
    }

    fn take_execution_frame(
        &self,
        function: &TypedCfgFunction,
        arguments: Vec<RuntimeValue>,
        captures: Vec<RuntimeValue>,
    ) -> Result<ExecutionFrame, RuntimeError> {
        self.take_execution_frame_from_iter(function, arguments.into_iter().map(Ok), captures)
    }

    fn take_execution_frame_from_iter(
        &self,
        function: &TypedCfgFunction,
        arguments: impl IntoIterator<Item = Result<RuntimeValue, RuntimeError>>,
        captures: impl IntoIterator<Item = RuntimeValue>,
    ) -> Result<ExecutionFrame, RuntimeError> {
        let mut frame = {
            let mut pool = self.recycled_frames.borrow_mut();
            let reusable = pool.frames.iter().rposition(|frame| {
                frame.locals.capacity() >= function.local_count
                    && frame.values.capacity() >= function.value_count
            });
            reusable.map_or_else(ExecutionFrame::default, |index| {
                let frame = pool.frames.swap_remove(index);
                pool.slot_count -= frame.retained_slot_capacity();
                frame
            })
        };
        initialize_execution_frame(&mut frame, function, arguments, captures)?;
        Ok(frame)
    }

    fn recycle_execution_frame(&self, mut frame: ExecutionFrame) {
        frame.clear_for_reuse();
        let slots = frame.retained_slot_capacity();
        let mut pool = self.recycled_frames.borrow_mut();
        if pool.frames.len() < MAX_RETAINED_EXECUTION_FRAMES
            && pool.slot_count.saturating_add(slots) <= MAX_RETAINED_FRAME_SLOTS
        {
            pool.slot_count += slots;
            pool.frames.push(frame);
        }
    }

    pub(crate) fn closure_function(
        &self,
        code: &ClosureCodeId,
    ) -> Option<&'program TypedCfgFunction> {
        self.closures.get(code).copied()
    }

    fn allocate_closure(
        &mut self,
        types: &TypeStore,
        code: ClosureCodeId,
        captures: Vec<RuntimeValue>,
        module: ModuleId,
        span: Span,
    ) -> Result<RuntimeValue, RuntimeError> {
        let fail = |kind| RuntimeError::at(module, span, kind);
        let capture_specs = {
            let function = self
                .closure_function(&code)
                .ok_or_else(|| fail(RuntimeErrorKind::MissingFunction))?;
            if function.closure_code != Some(code) {
                return Err(fail(RuntimeErrorKind::InvalidControlFlow));
            }
            function.captures.clone()
        };
        if capture_specs.len() != captures.len() {
            return Err(fail(RuntimeErrorKind::InvalidControlFlow));
        }
        for (capture, value) in capture_specs.iter().zip(&captures) {
            let valid = match capture.mode {
                CaptureMode::Value => {
                    runtime_value_matches_type(types, &self.tasks, value, capture.ty)
                }
                CaptureMode::SharedCell => match value {
                    RuntimeValue::Cell(handle) => match self.heap.get(*handle) {
                        Ok(RuntimeHeapObject::Cell(contents)) => {
                            runtime_value_matches_type(types, &self.tasks, contents, capture.ty)
                        }
                        _ => false,
                    },
                    _ => false,
                },
            };
            if !valid {
                return Err(fail(RuntimeErrorKind::InvalidControlFlow));
            }
        }
        let handle = self
            .heap
            .allocate(RuntimeHeapObject::Closure {
                code,
                captures: RuntimeClosureCaptures::Interpreter(captures),
            })
            .map_err(heap_error)?;
        Ok(RuntimeValue::Closure(handle))
    }

    /// Allocate a task record and interpreter CFG activation under the shared
    /// runtime owner. The interpreter still executes the activation and
    /// publishes its first outcome to the scheduler.
    pub(crate) fn create_interpreted_task(
        &mut self,
        function: &'program TypedCfgFunction,
        arguments: Vec<RuntimeValue>,
        captures: Vec<RuntimeValue>,
    ) -> Result<TaskId, RuntimeError> {
        self.create_interpreted_activation(function, arguments, captures, false)
    }

    fn create_interpreted_activation(
        &mut self,
        function: &'program TypedCfgFunction,
        arguments: Vec<RuntimeValue>,
        captures: Vec<RuntimeValue>,
        call_result: bool,
    ) -> Result<TaskId, RuntimeError> {
        if function.asynchronous == call_result {
            return Err(RuntimeError::at(
                function.module,
                UNKNOWN_SPAN,
                RuntimeErrorKind::InvalidControlFlow,
            ));
        }
        let identity = function_identity(function)
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidControlFlow))?;
        let registered = self.function_by_identity(identity);
        if !registered.is_some_and(|registered| std::ptr::eq(registered, function)) {
            return Err(RuntimeError::global(RuntimeErrorKind::MissingFunction));
        }
        let result_type = function
            .result
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidControlFlow))?;
        let frame = self.take_execution_frame(function, arguments, captures)?;
        Ok(self.tasks.insert(RuntimeTask {
            function: Some(identity),
            result_type,
            continuation: Some(TaskContinuation::Interpreted(frame)),
            state: RuntimeTaskState::Runnable,
            waiting_on: None,
            waiters: Vec::new(),
            cancellation_scope: self.active_cancellation_scope.clone(),
        }))
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn register_native_compilation_owner(
        &mut self,
        owner: crate::native_baseline::NativeCompilationOwner,
    ) {
        if self
            .native_compilation_owners
            .iter()
            .any(|registered| registered.same_owner(&owner))
        {
            return;
        }
        self.native_compilation_owners.push(owner);
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn ensure_native_declaration_compiled(
        &mut self,
        declaration: DeclarationId,
    ) -> Result<(), String> {
        if self.native_function_entries.contains_key(&declaration) {
            return Ok(());
        }
        for owner in &self.native_compilation_owners {
            if let Some(dispatch) = owner.ensure_declaration_compiled(self.program, declaration)? {
                self.native_function_entries
                    .insert(declaration, dispatch.function_address);
                if let Some(task_entry) = dispatch.task_entry {
                    self.native_task_entries.insert(declaration, task_entry);
                }
                return Ok(());
            }
        }
        if self
            .native_compilation_owners
            .iter()
            .any(|owner| !owner.is_published())
        {
            return Ok(());
        }
        Err(format!(
            "no native compilation owner contains checked function {}:{}",
            declaration.module.index(),
            declaration.item_index
        ))
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_function_entry(&self, declaration: &DeclarationId) -> Option<usize> {
        self.native_function_entries.get(declaration).copied()
    }

    #[cfg(feature = "solution-native-baseline")]
    fn record_native_invocation(&mut self, declaration: DeclarationId) -> u32 {
        let count = self
            .native_invocation_counts
            .entry(declaration)
            .or_default();
        *count = count.saturating_add(1);
        *count
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn set_native_type_facts(
        &mut self,
        arena: u64,
        tags: Vec<Option<u32>>,
        array_kinds: Vec<Option<crate::native_baseline::NativeArrayKinds>>,
    ) {
        self.native_type_arena = arena;
        self.native_type_tags = tags;
        self.native_array_kinds = array_kinds;
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_type_tag(&self, ty: TypeId) -> Option<u32> {
        if ty.arena_id() != self.native_type_arena {
            return None;
        }
        self.native_type_tags
            .get(ty.index() as usize)
            .copied()
            .flatten()
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_array_kinds(
        &self,
        ty: TypeId,
    ) -> Option<crate::native_baseline::NativeArrayKinds> {
        if ty.arena_id() != self.native_type_arena {
            return None;
        }
        self.native_array_kinds
            .get(ty.index() as usize)
            .copied()
            .flatten()
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_value_tag_matches_type(&self, ty: TypeId, tag: u32) -> bool {
        crate::native_baseline::native_value_tag_matches_type(self.program, ty, tag)
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_optional_heap_inner_type(
        &self,
        program: &TypedCfgProgram,
        ty: TypeId,
    ) -> Option<TypeId> {
        let Ok(TypeKind::Optional(inner)) = program.types().get(ty) else {
            return None;
        };
        if matches!(program.types().get(*inner), Ok(TypeKind::Optional(_)))
            || self.native_type_tag(*inner) != Some(crate::native_abi::VJ_VALUE_HEAP_HANDLE)
        {
            return None;
        }
        Some(*inner)
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn is_native_optional_heap_value(
        &self,
        program: &TypedCfgProgram,
        ty: TypeId,
    ) -> bool {
        self.native_optional_heap_inner_type(program, ty).is_some()
            || crate::native_baseline::is_native_optional_int(program, ty)
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_value_matches_prevalidated_type(
        &self,
        value: &RuntimeValue,
        ty: TypeId,
        program: &TypedCfgProgram,
    ) -> bool {
        let types = program.types();
        if self.native_type_tag(ty).is_none() {
            return false;
        }
        match (types.get(ty), value) {
            (Ok(TypeKind::Function { .. }), value) => {
                matches!(value, RuntimeValue::Function(_) | RuntimeValue::Closure(_))
            }
            (Ok(TypeKind::Optional(inner)), RuntimeValue::Null) => {
                self.native_type_tag(ty).is_some() && self.native_type_tag(*inner).is_some()
            }
            (Ok(TypeKind::Optional(inner)), value) => {
                self.native_value_matches_prevalidated_type(value, *inner, program)
            }
            (Ok(TypeKind::Array(element)), RuntimeValue::Array(values)) => {
                values.len() <= crate::native_values::MAX_NATIVE_INT_ARRAY_LENGTH
                    && self.native_type_tag(*element).is_some()
                    && values.iter().all(|value| {
                        self.native_value_matches_prevalidated_type(value, *element, program)
                    })
            }
            (
                Ok(TypeKind::Nominal { declaration, .. }),
                RuntimeValue::Enum {
                    declaration: actual,
                    variant,
                    payload,
                },
            ) => {
                actual == declaration
                    && program.enum_variant_payload_count(*declaration, *variant)
                        == Some(payload.len())
            }
            _ => self.native_value_matches_type(value, ty, types),
        }
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_heap_value_matches_prevalidated_type(
        &self,
        value: crate::native_abi::VjValue,
        ty: TypeId,
        program: &TypedCfgProgram,
    ) -> bool {
        if value.is_nullable_heap_handle_sentinel() {
            return matches!(program.types().get(ty), Ok(TypeKind::Optional(_)))
                && self.native_value_matches_prevalidated_type(&RuntimeValue::Null, ty, program);
        }
        let Ok(handle) = self.native_values.normalize(value) else {
            return false;
        };
        if let Ok(TypeKind::Optional(inner)) = program.types().get(ty) {
            return self.native_heap_value_matches_prevalidated_type(value, *inner, program);
        }
        if let Ok(Some(native_struct)) = self.native_values.native_struct_ref(handle) {
            return native_struct.type_id == ty;
        }
        if let Ok(Some(element_type)) = self.native_values.native_array_type(handle) {
            return matches!(program.types().get(ty), Ok(TypeKind::Array(expected)) if *expected == element_type);
        }
        self.native_values.get(handle).is_ok_and(|runtime_value| {
            self.native_value_matches_prevalidated_type(runtime_value, ty, program)
        })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_task_entry(
        &self,
        declaration: &DeclarationId,
    ) -> Option<crate::native_baseline::NativeTaskEntry> {
        self.native_task_entries.get(declaration).cloned()
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn ready_or_schedule_native_task(
        &mut self,
        declaration: DeclarationId,
    ) -> Option<crate::native_baseline::NativeTaskEntry> {
        if let Some(entry) = self.native_task_entry(&declaration) {
            return Some(entry);
        }
        for owner in &self.native_compilation_owners {
            if let Some(task) = owner.ready_or_schedule_task(declaration) {
                for &(target, address) in task.direct_addresses.iter() {
                    self.native_function_entries
                        .entry(target)
                        .or_insert(address);
                }
                self.native_task_entries
                    .insert(declaration, task.entry.clone());
                return Some(task.entry);
            }
        }
        None
    }

    #[cfg(all(
        feature = "solution-native-baseline",
        feature = "execution-diagnostics"
    ))]
    pub(crate) fn note_native_direct_compile_miss(&mut self) {
        self.diagnostics.native_direct_compile_misses += 1;
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn create_cold_native_child(
        &mut self,
        function: &TypedCfgFunction,
        arguments: Vec<RuntimeValue>,
        captures: Vec<RuntimeValue>,
        call_result: bool,
    ) -> Result<TaskId, RuntimeError> {
        let function = CfgFunctionIdentity::of(function).and_then(|identity| self.function_by_identity(identity))
        .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::MissingFunction))?;
        let task =
            self.create_interpreted_activation(function, arguments, captures, call_result)?;
        #[cfg(feature = "execution-diagnostics")]
        {
            self.diagnostics.native_cold_task_creates += 1;
            self.diagnostics.native_cold_sync_task_creates += u64::from(call_result);
        }
        Ok(task)
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn permits_synchronous_native_task(&self, declaration: DeclarationId) -> bool {
        if let Some(entry) = self.native_task_entries.get(&declaration) {
            return entry.allows_sync_call;
        }
        self.native_compilation_owners
            .iter()
            .any(|owner| owner.permits_synchronous_task(declaration))
    }

    #[cfg(all(test, feature = "solution-native-baseline"))]
    pub(crate) fn native_task_entries_have_live_owner_for_test(&self) -> bool {
        !self.native_task_entries.is_empty()
            && self.native_task_entries.iter().all(|(declaration, entry)| {
                self.native_compilation_owners
                    .iter()
                    .any(|owner| owner.owns_task_entry_for_test(*declaration, entry.step))
            })
    }

    #[cfg(any(feature = "solution-native-baseline",))]
    pub(crate) fn begin_native_safepoint(&mut self, values: Vec<crate::native_abi::VjValue>) {
        self.active_native_roots.push(values);
    }

    #[cfg(all(
        feature = "solution-native-baseline",
        feature = "execution-diagnostics"
    ))]
    pub(crate) fn set_diagnostic_native_safepoint_source(&mut self, source_start: Option<usize>) {
        self.native_values
            .set_diagnostic_active_source_start(source_start);
    }

    #[cfg(any(feature = "solution-native-baseline",))]
    pub(crate) fn native_value_arena_id(&self) -> u32 {
        self.native_values.arena_id()
    }

    #[cfg(any(feature = "solution-native-baseline",))]
    pub(crate) fn native_task_arena_id(&self) -> u32 {
        self.tasks.id
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn box_native_any(
        &mut self,
        value: RuntimeValue,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        self.native_values
            .insert(value)
            .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle))
    }

    #[cfg(any(feature = "solution-native-baseline",))]
    pub(crate) fn intern_native_string(
        &mut self,
        value: Arc<str>,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        self.native_values
            .intern_string(value)
            .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle))
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn intern_native_program_string_literal(
        &mut self,
        literal_id: u32,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        let index = usize::try_from(literal_id)
            .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle))?;
        let Some(handle) = self
            .native_string_literal_handles
            .get(index)
            .copied()
            .flatten()
        else {
            let value = self
                .program
                .string_literal(index)
                .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle))?;
            let handle = self.intern_native_string(value)?;
            let slot = self
                .native_string_literal_handles
                .get_mut(index)
                .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle))?;
            *slot = Some(handle);
            return Ok(handle);
        };
        Ok(handle)
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn insert_native_bytes(
        &mut self,
        value: Bytes,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        self.native_values.insert_bytes(value).map_err(|error| {
            RuntimeError::global(match error {
                crate::native_values::NativeValueError::CapacityExceeded => {
                    RuntimeErrorKind::HeapHandleExhausted
                }
                _ => RuntimeErrorKind::InvalidHeapHandle,
            })
        })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn insert_native_optional_int(
        &mut self,
        value: i64,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        self.native_values
            .insert(RuntimeValue::Integer(value))
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::CapacityExceeded
                    | crate::native_values::NativeValueError::SlotIdExhausted => {
                        RuntimeErrorKind::HeapHandleExhausted
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                })
            })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn insert_native_http_route_index(
        &mut self,
        value: HttpRouteIndexValue,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        self.native_values
            .insert(RuntimeValue::HttpRouteIndex(value))
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::CapacityExceeded => {
                        RuntimeErrorKind::HeapHandleExhausted
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                })
            })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn create_native_int_array(
        &mut self,
        values: Vec<i64>,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        // Generated code receives only a generation-checked arena handle.
        // Safepoint root maps let the owner reclaim dead arrays and reuse the
        // bounded live-value budget during a long-running execution.
        self.native_values
            .insert_int_array(values)
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::CapacityExceeded => {
                        RuntimeErrorKind::HeapHandleExhausted
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                })
            })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn create_native_struct(
        &mut self,
        declaration: DeclarationId,
        type_arguments: Vec<TypeId>,
        fields: Vec<(String, RuntimeValue)>,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        self.native_values
            .insert_nominal_struct(declaration, type_arguments, fields)
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::CapacityExceeded => {
                        RuntimeErrorKind::HeapHandleExhausted
                    }
                    crate::native_values::NativeValueError::InvalidValue => {
                        RuntimeErrorKind::InvalidStructValue
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                })
            })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn create_native_closure(
        &mut self,
        types: &TypeStore,
        code: ClosureCodeId,
        captures: Vec<crate::native_abi::VjValue>,
        module: ModuleId,
        span: Span,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        let fail = |kind| RuntimeError::at(module, span, kind);
        let value_arena = self.native_value_arena_id();
        let task_arena = self.native_task_arena_id();
        let captures = captures
            .into_iter()
            .map(|mut value| {
                match value.tag {
                    crate::native_abi::VJ_VALUE_TASK_HANDLE if value.auxiliary == 0 => {
                        value.auxiliary = task_arena;
                    }
                    crate::native_abi::VJ_VALUE_HEAP_HANDLE if value.auxiliary == 0 => {
                        value.auxiliary = value_arena;
                    }
                    _ => {}
                }
                value
            })
            .collect::<Vec<_>>();
        let function = self
            .closure_function(&code)
            .ok_or_else(|| fail(RuntimeErrorKind::MissingFunction))?;
        if function.closure_code != Some(code) || function.captures.len() != captures.len() {
            return Err(fail(RuntimeErrorKind::InvalidControlFlow));
        }
        for (capture, value) in function.captures.iter().zip(&captures) {
            let valid = match capture.mode {
                CaptureMode::Value => crate::native_baseline::decode_native_typed_value(
                    *value,
                    capture.ty,
                    self,
                    self.program,
                )
                .is_ok(),
                CaptureMode::SharedCell => self
                    .native_cell_reference(*value, capture.ty, types)
                    .is_ok(),
            };
            if !valid {
                return Err(fail(RuntimeErrorKind::ArgumentTypeMismatch));
            }
        }
        let handle = self
            .heap
            .allocate(RuntimeHeapObject::Closure {
                code,
                captures: RuntimeClosureCaptures::Native(captures.into()),
            })
            .map_err(heap_error)?;
        let closure = RuntimeValue::Closure(handle);
        self.native_values.insert(closure).map_err(|error| {
            RuntimeError::global(match error {
                crate::native_values::NativeValueError::CapacityExceeded => {
                    RuntimeErrorKind::HeapHandleExhausted
                }
                _ => RuntimeErrorKind::InvalidHeapHandle,
            })
        })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn create_native_struct_from_abi(
        &mut self,
        type_id: TypeId,
        fields: Vec<crate::native_values::NativeStructField>,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        if !matches!(
            self.program.types().get(type_id),
            Ok(TypeKind::Nominal { .. })
        ) {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidStructValue));
        }
        self.native_values
            .insert_native_struct(type_id, fields)
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::CapacityExceeded
                    | crate::native_values::NativeValueError::SlotIdExhausted => {
                        RuntimeErrorKind::HeapHandleExhausted
                    }
                    crate::native_values::NativeValueError::InvalidValue => {
                        RuntimeErrorKind::InvalidStructValue
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                })
            })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn create_native_cell(
        &mut self,
        value: RuntimeValue,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        let cell = self
            .heap
            .allocate(RuntimeHeapObject::Cell(value))
            .map_err(heap_error)?;
        self.native_values
            .insert(RuntimeValue::Cell(cell))
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::CapacityExceeded
                    | crate::native_values::NativeValueError::SlotIdExhausted => {
                        RuntimeErrorKind::HeapHandleExhausted
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                })
            })
    }

    pub(crate) fn load_global_value(
        &self,
        program: &TypedCfgProgram,
        declaration: DeclarationId,
        expected_type: TypeId,
    ) -> Result<RuntimeValue, RuntimeError> {
        let global = program
            .modules
            .iter()
            .flat_map(|module| &module.globals)
            .find(|global| global.declaration == declaration)
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::MissingGlobal))?;
        if global.ty != expected_type {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
        }
        let value = self
            .globals
            .get(&declaration)
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::MissingGlobal))?;
        if !runtime_value_matches_type(program.types(), &self.tasks, value, global.ty) {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
        }
        Ok(value.clone())
    }

    pub(crate) fn store_global_value(
        &mut self,
        program: &TypedCfgProgram,
        declaration: DeclarationId,
        value: RuntimeValue,
        expected_type: TypeId,
    ) -> Result<(), RuntimeError> {
        let global = program
            .modules
            .iter()
            .flat_map(|module| &module.globals)
            .find(|global| global.declaration == declaration)
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::MissingGlobal))?;
        let initializing_immutable_global = !global.mutable
            && matches!(self.initialization, InitializationState::Running)
            && !self.globals.contains_key(&declaration);
        if (!global.mutable && !initializing_immutable_global)
            || global.ty != expected_type
            || !runtime_value_matches_type(program.types(), &self.tasks, &value, global.ty)
        {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
        }
        self.globals.insert(declaration, value);
        Ok(())
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_cell_reference(
        &self,
        value: crate::native_abi::VjValue,
        expected_type: TypeId,
        types: &TypeStore,
    ) -> Result<RuntimeValue, RuntimeError> {
        let value = self.decode_native_heap_value_at(value, "execution.native_cell_reference")?;
        let RuntimeValue::Cell(handle) = value else {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle));
        };
        let RuntimeHeapObject::Cell(contents) = self.heap.get(handle).map_err(heap_error)? else {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle));
        };
        if !runtime_value_matches_type(types, &self.tasks, contents, expected_type) {
            return Err(RuntimeError::global(RuntimeErrorKind::ArgumentTypeMismatch));
        }
        Ok(RuntimeValue::Cell(handle))
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn encode_native_cell_reference(
        &mut self,
        value: RuntimeValue,
        expected_type: TypeId,
        types: &TypeStore,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        let RuntimeValue::Cell(handle) = value else {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle));
        };
        let RuntimeHeapObject::Cell(contents) = self.heap.get(handle).map_err(heap_error)? else {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle));
        };
        if !runtime_value_matches_type(types, &self.tasks, contents, expected_type) {
            return Err(RuntimeError::global(RuntimeErrorKind::ArgumentTypeMismatch));
        }
        self.native_values
            .insert(RuntimeValue::Cell(handle))
            .map_err(|_| RuntimeError::global(RuntimeErrorKind::HeapHandleExhausted))
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn load_native_cell(
        &self,
        value: crate::native_abi::VjValue,
        expected_type: TypeId,
        types: &TypeStore,
    ) -> Result<RuntimeValue, RuntimeError> {
        let value = self.native_cell_reference(value, expected_type, types)?;
        let RuntimeValue::Cell(handle) = value else {
            unreachable!("native_cell_reference returns a cell")
        };
        let RuntimeHeapObject::Cell(contents) = self.heap.get(handle).map_err(heap_error)? else {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle));
        };
        Ok(contents.clone())
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn store_native_cell(
        &mut self,
        cell: crate::native_abi::VjValue,
        value: RuntimeValue,
        expected_type: TypeId,
        types: &TypeStore,
    ) -> Result<(), RuntimeError> {
        if !runtime_value_matches_type(types, &self.tasks, &value, expected_type) {
            return Err(RuntimeError::global(RuntimeErrorKind::ArgumentTypeMismatch));
        }
        let cell = self.native_cell_reference(cell, expected_type, types)?;
        let RuntimeValue::Cell(handle) = cell else {
            unreachable!("native_cell_reference returns a cell")
        };
        let RuntimeHeapObject::Cell(contents) = self.heap.get_mut(handle).map_err(heap_error)?
        else {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle));
        };
        *contents = value;
        Ok(())
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn encode_native_closure_reference(
        &mut self,
        closure: HeapId,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        self.native_values
            .insert(RuntimeValue::Closure(closure))
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::CapacityExceeded => {
                        RuntimeErrorKind::HeapHandleExhausted
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                })
            })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_closure_matches_function_type(
        &self,
        closure: HeapId,
        function_type: TypeId,
    ) -> bool {
        let Ok(RuntimeHeapObject::Closure { code, .. }) = self.heap.get(closure) else {
            return false;
        };
        self.closure_function(code).is_some_and(|function| {
            crate::native_baseline::native_closure_signature_matches(
                self.program,
                function_type,
                function,
            )
        })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_closure_captures(
        &mut self,
        value: crate::native_abi::VjValue,
        expected_code: ClosureCodeId,
        program: &TypedCfgProgram,
    ) -> Result<std::sync::Arc<[crate::native_abi::VjValue]>, RuntimeError> {
        let RuntimeValue::Closure(handle) =
            self.decode_native_heap_value_at(value, "execution.native_closure_captures")?
        else {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle));
        };
        let (code, captures) = match self.heap.get(handle).map_err(heap_error)? {
            RuntimeHeapObject::Closure { code, captures } => (*code, captures.clone()),
            RuntimeHeapObject::Cell(_) => {
                return Err(RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle));
            }
        };
        if code != expected_code {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
        }
        let capture_specs = self
            .closure_function(&code)
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::MissingFunction))?
            .captures
            .clone();
        let capture_count = match &captures {
            RuntimeClosureCaptures::Interpreter(values) => values.len(),
            #[cfg(feature = "solution-native-baseline")]
            RuntimeClosureCaptures::Native(values) => values.len(),
        };
        if capture_count != capture_specs.len() {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
        }
        if let RuntimeClosureCaptures::Native(values) = &captures {
            return Ok(std::sync::Arc::clone(values));
        }
        let RuntimeClosureCaptures::Interpreter(values) = captures else {
            unreachable!("native closure capture variant was handled above")
        };
        let mut encoded = Vec::with_capacity(values.len());
        for (value, capture) in values.into_iter().zip(&capture_specs) {
            let abi_value = match capture.mode {
                CaptureMode::Value => {
                    if !runtime_value_matches_type(program.types(), &self.tasks, &value, capture.ty)
                    {
                        return Err(RuntimeError::global(RuntimeErrorKind::ArgumentTypeMismatch));
                    }
                    crate::native_baseline::encode_native_resume_value(
                        self,
                        value,
                        capture.ty,
                        program,
                        "native-closure-capture",
                    )?
                }
                CaptureMode::SharedCell => {
                    let RuntimeValue::Cell(handle) = value else {
                        return Err(RuntimeError::global(RuntimeErrorKind::ArgumentTypeMismatch));
                    };
                    let contents = match self.heap.get(handle).map_err(heap_error)? {
                        RuntimeHeapObject::Cell(contents) => contents,
                        RuntimeHeapObject::Closure { .. } => {
                            return Err(RuntimeError::global(
                                RuntimeErrorKind::ArgumentTypeMismatch,
                            ));
                        }
                    };
                    if !runtime_value_matches_type(
                        program.types(),
                        &self.tasks,
                        contents,
                        capture.ty,
                    ) {
                        return Err(RuntimeError::global(RuntimeErrorKind::ArgumentTypeMismatch));
                    }
                    self.encode_native_cell_reference(
                        RuntimeValue::Cell(handle),
                        capture.ty,
                        program.types(),
                    )?
                }
            };
            encoded.push(abi_value);
        }
        let encoded: std::sync::Arc<[crate::native_abi::VjValue]> = encoded.into();
        match self.heap.get_mut(handle).map_err(heap_error)? {
            RuntimeHeapObject::Closure {
                code: current_code,
                captures,
            } if *current_code == code => match captures {
                RuntimeClosureCaptures::Interpreter(_) => {
                    *captures = RuntimeClosureCaptures::Native(std::sync::Arc::clone(&encoded));
                }
                RuntimeClosureCaptures::Native(current) => {
                    return Ok(std::sync::Arc::clone(current));
                }
            },
            _ => return Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow)),
        }
        Ok(encoded)
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_closure_target(
        &self,
        value: crate::native_abi::VjValue,
    ) -> Result<ClosureCodeId, RuntimeError> {
        let value = self.decode_native_heap_value_at(value, "execution.native_closure_target")?;
        let RuntimeValue::Closure(handle) = value else {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle));
        };
        match self.heap.get(handle).map_err(heap_error)? {
            RuntimeHeapObject::Closure { code, .. } => Ok(*code),
            _ => Err(RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle)),
        }
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_struct_field(
        &mut self,
        handle: crate::native_abi::VjValue,
        expected_type_id: TypeId,
        field_index: usize,
        expected_type: TypeId,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        let handle = self.normalize_native_heap_handle(handle)?;
        match self.native_values.native_struct_field(
            handle,
            expected_type_id,
            field_index,
            expected_type,
        ) {
            Ok(Some(value)) => return Ok(value),
            Ok(None) => {}
            Err(error) => {
                return Err(RuntimeError::global(match error {
                    crate::native_values::NativeValueError::InvalidValue
                    | crate::native_values::NativeValueError::InvalidIndex => {
                        RuntimeErrorKind::InvalidStructValue
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                }));
            }
        }
        let value = self
            .native_values
            .get(handle)
            .cloned()
            .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle))?;
        let (expected_declaration, expected_type_arguments) =
            match self.program.types().get(expected_type_id) {
                Ok(TypeKind::Nominal {
                    declaration,
                    arguments,
                }) => (*declaration, arguments.clone()),
                _ => return Err(RuntimeError::global(RuntimeErrorKind::InvalidStructValue)),
            };
        let field_value = match value {
            RuntimeValue::HttpRouteIndex(index)
                if index.declaration() == expected_declaration && field_index == 0 =>
            {
                RuntimeValue::Integer(
                    i64::try_from(index.route_count())
                        .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidStructValue))?,
                )
            }
            RuntimeValue::Struct {
                declaration,
                type_arguments,
                fields,
            } if declaration == expected_declaration
                && type_arguments.as_ref() == expected_type_arguments =>
            {
                fields
                    .get(field_index)
                    .map(|(_, value)| value.clone())
                    .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::MissingStructField))?
            }
            _ => return Err(RuntimeError::global(RuntimeErrorKind::InvalidStructValue)),
        };
        crate::native_baseline::encode_native_typed_value(
            field_value,
            expected_type,
            self,
            self.program,
            "native-struct-field-load",
        )
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn set_native_struct_field_abi(
        &mut self,
        handle: crate::native_abi::VjValue,
        expected_type_id: TypeId,
        field_index: usize,
        expected_type: TypeId,
        value: crate::native_abi::VjValue,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        let handle = self.normalize_native_heap_handle(handle)?;
        match self.native_values.set_native_struct_field(
            handle,
            expected_type_id,
            field_index,
            expected_type,
            value,
        ) {
            Ok(Some(updated)) => return Ok(updated),
            Ok(None) => {}
            Err(error) => {
                return Err(RuntimeError::global(match error {
                    crate::native_values::NativeValueError::CapacityExceeded
                    | crate::native_values::NativeValueError::SlotIdExhausted => {
                        RuntimeErrorKind::HeapHandleExhausted
                    }
                    crate::native_values::NativeValueError::InvalidValue
                    | crate::native_values::NativeValueError::InvalidIndex => {
                        RuntimeErrorKind::InvalidStructValue
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                }));
            }
        }

        let current = self
            .native_values
            .get(handle)
            .cloned()
            .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle))?;
        let RuntimeValue::Struct {
            declaration: actual_declaration,
            type_arguments: actual_type_arguments,
            fields,
        } = current
        else {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidStructValue));
        };
        let (declaration, type_arguments) = match self.program.types().get(expected_type_id) {
            Ok(TypeKind::Nominal {
                declaration,
                arguments,
            }) => (*declaration, arguments),
            _ => return Err(RuntimeError::global(RuntimeErrorKind::InvalidStructValue)),
        };
        if actual_declaration != declaration || actual_type_arguments.as_ref() != type_arguments {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidStructValue));
        }
        let mut fields = fields.to_vec();
        let Some((_, field_value)) = fields.get_mut(field_index) else {
            return Err(RuntimeError::global(RuntimeErrorKind::MissingStructField));
        };
        if !runtime_value_matches_type(
            self.program.types(),
            &self.tasks,
            field_value,
            expected_type,
        ) {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidStructValue));
        }
        let replacement = crate::native_baseline::decode_native_typed_value(
            value,
            expected_type,
            self,
            self.program,
        )?;
        if !runtime_value_matches_type(
            self.program.types(),
            &self.tasks,
            &replacement,
            expected_type,
        ) {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidStructValue));
        }
        *field_value = replacement;
        self.native_values
            .insert(RuntimeValue::Struct {
                declaration,
                type_arguments: actual_type_arguments,
                fields: Arc::from(fields),
            })
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::CapacityExceeded
                    | crate::native_values::NativeValueError::SlotIdExhausted => {
                        RuntimeErrorKind::HeapHandleExhausted
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                })
            })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn create_native_array(
        &mut self,
        values: Vec<RuntimeValue>,
        origin: &'static str,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        self.native_values
            .insert_array_with_origin(values, origin)
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::CapacityExceeded => {
                        RuntimeErrorKind::HeapHandleExhausted
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                })
            })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn create_native_value_array(
        &mut self,
        element_type: TypeId,
        values: Vec<crate::native_abi::VjValue>,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        if self.native_type_tag(element_type).is_none() {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidOperand));
        }
        for value in &values {
            if value.tag == crate::native_abi::VJ_VALUE_TASK_HANDLE {
                self.decode_native_task(*value)?;
            }
        }
        self.native_values
            .insert_native_array(element_type, values)
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::CapacityExceeded
                    | crate::native_values::NativeValueError::SlotIdExhausted => {
                        RuntimeErrorKind::HeapHandleExhausted
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                })
            })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn create_native_enum(
        &mut self,
        declaration: DeclarationId,
        variant: usize,
        payload: Vec<RuntimeValue>,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        self.native_values
            .insert_enum(declaration, variant, payload)
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::CapacityExceeded => {
                        RuntimeErrorKind::HeapHandleExhausted
                    }
                    _ => RuntimeErrorKind::InvalidEnumValue,
                })
            })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_enum_details(
        &self,
        handle: crate::native_abi::VjValue,
    ) -> Result<(DeclarationId, usize, usize), RuntimeError> {
        let handle = self.normalize_native_heap_handle(handle)?;
        let value = self
            .native_values
            .get(handle)
            .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle))?
            .clone();
        match value {
            RuntimeValue::Enum {
                declaration,
                variant,
                payload,
            } => Ok((declaration, variant, payload.len())),
            _ => Err(RuntimeError::global(RuntimeErrorKind::InvalidEnumValue)),
        }
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_enum_payload(
        &self,
        handle: crate::native_abi::VjValue,
        declaration: DeclarationId,
        variant: usize,
        payload_index: usize,
        expected_payload_count: usize,
        expected_type: TypeId,
        types: &TypeStore,
    ) -> Result<RuntimeValue, RuntimeError> {
        let handle = self.normalize_native_heap_handle(handle)?;
        let value = self
            .native_values
            .get(handle)
            .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle))?
            .clone();
        let RuntimeValue::Enum {
            declaration: actual_declaration,
            variant: actual_variant,
            payload,
        } = value
        else {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidEnumValue));
        };
        if actual_declaration != declaration
            || actual_variant != variant
            || payload.len() != expected_payload_count
        {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidEnumValue));
        }
        let value = payload
            .get(payload_index)
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidEnumValue))?;
        if !runtime_value_matches_type(types, &self.tasks, value, expected_type) {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidEnumValue));
        }
        Ok(value.clone())
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_value_matches_type(
        &self,
        value: &RuntimeValue,
        ty: TypeId,
        types: &TypeStore,
    ) -> bool {
        runtime_value_matches_type(types, &self.tasks, value, ty)
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_array_length(
        &self,
        handle: crate::native_abi::VjValue,
    ) -> Result<usize, RuntimeError> {
        let handle = match self.normalize_native_heap_handle(handle) {
            Ok(handle) => handle,
            Err(error) => {
                #[cfg(feature = "execution-diagnostics")]
                eprintln!(
                    "[VJ_NATIVE_ARRAY_LENGTH_BAD_HANDLE] phase=normalize raw={handle:?} arena={} active={:?} error={error:?}",
                    self.native_values.arena_id(),
                    self.diagnostics.active_native_function,
                );
                return Err(error);
            }
        };
        let length = self.native_values.array_len(handle);
        #[cfg(feature = "execution-diagnostics")]
        if let Err(error) = &length {
            eprintln!(
                "[VJ_NATIVE_ARRAY_LENGTH_BAD_HANDLE] phase=array-len handle={handle:?} arena={} active={:?} native_error={error:?}",
                self.native_values.arena_id(),
                self.diagnostics.active_native_function,
            );
        }
        length.map_err(|error| {
            RuntimeError::global(match error {
                crate::native_values::NativeValueError::InvalidValue => {
                    RuntimeErrorKind::InvalidOperand
                }
                _ => RuntimeErrorKind::InvalidHeapHandle,
            })
        })
    }

    #[cfg(feature = "solution-native-baseline")]
    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_value_array_element_if_typed(
        &self,
        handle: crate::native_abi::VjValue,
        index: i64,
        element_type: TypeId,
    ) -> Result<Option<crate::native_abi::VjValue>, RuntimeError> {
        let handle = self.normalize_native_heap_handle(handle)?;
        self.native_values
            .native_array_element_if_typed(handle, index, element_type)
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::InvalidIndex => {
                        RuntimeErrorKind::InvalidIndex
                    }
                    crate::native_values::NativeValueError::InvalidValue => {
                        RuntimeErrorKind::InvalidOperand
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                })
            })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn append_native_value_array_element(
        &mut self,
        array: crate::native_abi::VjValue,
        element_type: TypeId,
        value: crate::native_abi::VjValue,
    ) -> Result<Option<crate::native_abi::VjValue>, RuntimeError> {
        let array = self.normalize_native_heap_handle(array)?;
        if value.tag == crate::native_abi::VJ_VALUE_TASK_HANDLE {
            self.decode_native_task(value)?;
        }
        self.native_values
            .append_native_array_element(array, element_type, value)
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::CapacityExceeded => {
                        RuntimeErrorKind::HeapHandleExhausted
                    }
                    crate::native_values::NativeValueError::InvalidValue => {
                        RuntimeErrorKind::InvalidOperand
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                })
            })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn set_native_value_array_element(
        &mut self,
        array: crate::native_abi::VjValue,
        index: i64,
        element_type: TypeId,
        value: crate::native_abi::VjValue,
    ) -> Result<Option<crate::native_abi::VjValue>, RuntimeError> {
        let array = self.normalize_native_heap_handle(array)?;
        if value.tag == crate::native_abi::VJ_VALUE_TASK_HANDLE {
            self.decode_native_task(value)?;
        }
        self.native_values
            .set_native_array_element(array, index, element_type, value)
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::CapacityExceeded => {
                        RuntimeErrorKind::HeapHandleExhausted
                    }
                    crate::native_values::NativeValueError::InvalidIndex => {
                        RuntimeErrorKind::InvalidIndex
                    }
                    crate::native_values::NativeValueError::InvalidValue => {
                        RuntimeErrorKind::InvalidOperand
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                })
            })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_array_element(
        &self,
        handle: crate::native_abi::VjValue,
        index: i64,
    ) -> Result<RuntimeValue, RuntimeError> {
        let handle = self.normalize_native_heap_handle(handle)?;
        self.native_values
            .array_element(handle, index)
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::InvalidIndex => {
                        RuntimeErrorKind::InvalidIndex
                    }
                    crate::native_values::NativeValueError::InvalidValue => {
                        RuntimeErrorKind::InvalidOperand
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                })
            })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_string_array_index(
        &mut self,
        handle: crate::native_abi::VjValue,
        index: i64,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        let index = usize::try_from(index)
            .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidIndex))?;
        let handle = self.normalize_native_heap_handle(handle)?;
        let value = {
            let RuntimeValue::Array(values) = self
                .native_values
                .get(handle)
                .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle))?
                .clone()
            else {
                return Err(RuntimeError::global(RuntimeErrorKind::InvalidOperand));
            };
            let Some(RuntimeValue::String(value)) = values.get(index) else {
                return Err(RuntimeError::global(if index >= values.len() {
                    RuntimeErrorKind::InvalidIndex
                } else {
                    RuntimeErrorKind::InvalidOperand
                }));
            };
            value.clone()
        };
        self.intern_native_string(value)
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn append_native_array_value(
        &mut self,
        array: crate::native_abi::VjValue,
        value: RuntimeValue,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        let array = self.normalize_native_heap_handle(array)?;
        self.native_values
            .append_array_value(array, value)
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::CapacityExceeded => {
                        RuntimeErrorKind::HeapHandleExhausted
                    }
                    crate::native_values::NativeValueError::InvalidValue => {
                        RuntimeErrorKind::InvalidOperand
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                })
            })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn set_native_array_element(
        &mut self,
        array: crate::native_abi::VjValue,
        index: i64,
        value: RuntimeValue,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        let array = self.normalize_native_heap_handle(array)?;
        self.native_values
            .set_array_element(array, index, value)
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::CapacityExceeded => {
                        RuntimeErrorKind::HeapHandleExhausted
                    }
                    crate::native_values::NativeValueError::InvalidIndex => {
                        RuntimeErrorKind::InvalidIndex
                    }
                    crate::native_values::NativeValueError::InvalidValue => {
                        RuntimeErrorKind::InvalidOperand
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                })
            })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_int_array_index(
        &self,
        handle: crate::native_abi::VjValue,
        index: i64,
    ) -> Result<i64, RuntimeError> {
        let array = self.decode_native_heap_value_at(handle, "execution.native_int_array_index")?;
        let RuntimeValue::Array(values) = array else {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidOperand));
        };
        let index = usize::try_from(index)
            .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidIndex))?;
        match values.get(index) {
            Some(RuntimeValue::Integer(value)) => Ok(*value),
            Some(_) => Err(RuntimeError::global(RuntimeErrorKind::InvalidOperand)),
            None => Err(RuntimeError::global(RuntimeErrorKind::InvalidIndex)),
        }
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn create_native_nominal_struct_array(
        &mut self,
        declaration: DeclarationId,
        handles: Vec<crate::native_abi::VjValue>,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        let mut values = Vec::with_capacity(handles.len());
        for handle in handles {
            let value = self.decode_native_heap_value_at(
                handle,
                "execution.create_native_nominal_struct_array",
            )?;
            if !matches!(
                &value,
                RuntimeValue::Struct {
                    declaration: actual,
                    type_arguments,
                    ..
                } if *actual == declaration && type_arguments.is_empty()
            ) {
                return Err(RuntimeError::global(RuntimeErrorKind::InvalidStructValue));
            }
            values.push(value);
        }
        self.native_values
            .insert_nominal_struct_array(declaration, values)
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::CapacityExceeded => {
                        RuntimeErrorKind::HeapHandleExhausted
                    }
                    crate::native_values::NativeValueError::InvalidValue => {
                        RuntimeErrorKind::InvalidStructValue
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                })
            })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_nominal_struct_array_index(
        &mut self,
        array: crate::native_abi::VjValue,
        index: i64,
        expected_declaration: DeclarationId,
        expected_element_type: TypeId,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        let array = self.normalize_native_heap_handle(array)?;
        if let Some(element) =
            self.native_value_array_element_if_typed(array, index, expected_element_type)?
        {
            let element = self.normalize_native_heap_handle(element)?;
            let native_struct = self
                .native_values
                .native_struct_ref(element)
                .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle))?
                .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidOperand))?;
            if native_struct.type_id != expected_element_type
                || !matches!(
                    self.program.types().get(native_struct.type_id),
                    Ok(TypeKind::Nominal { declaration, arguments })
                        if *declaration == expected_declaration && arguments.is_empty()
                )
            {
                return Err(RuntimeError::global(RuntimeErrorKind::InvalidStructValue));
            }
            return Ok(element);
        }
        let value = self
            .native_values
            .array_element(array, index)
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::InvalidIndex => {
                        RuntimeErrorKind::InvalidIndex
                    }
                    crate::native_values::NativeValueError::InvalidValue => {
                        RuntimeErrorKind::InvalidOperand
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                })
            })?;
        let RuntimeValue::Struct {
            declaration,
            type_arguments,
            fields,
        } = value
        else {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidOperand));
        };
        if declaration != expected_declaration || !type_arguments.is_empty() {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidStructValue));
        }
        self.native_values
            .insert_nominal_struct(declaration, Vec::new(), fields.to_vec())
            .map_err(|error| {
                RuntimeError::global(match error {
                    crate::native_values::NativeValueError::CapacityExceeded => {
                        RuntimeErrorKind::HeapHandleExhausted
                    }
                    crate::native_values::NativeValueError::InvalidValue => {
                        RuntimeErrorKind::InvalidStructValue
                    }
                    _ => RuntimeErrorKind::InvalidHeapHandle,
                })
            })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn sweep_native_values_if_due(&mut self) -> Result<(), RuntimeError> {
        self.sweep_native_values_if_due_with_roots(&[])
    }

    #[cfg(feature = "solution-native-baseline")]
    fn sweep_native_values_if_due_with_roots(
        &mut self,
        additional_roots: &[crate::native_abi::VjValue],
    ) -> Result<(), RuntimeError> {
        if !self.native_values.collection_due() {
            return Ok(());
        }
        #[cfg(feature = "execution-diagnostics")]
        let sweep_started = std::time::Instant::now();
        let result = self.with_runtime_graph_workspace(|state, workspace| {
            let epoch = state.mark_runtime_graph(None, workspace, additional_roots)?;
            state
                .native_values
                .sweep_marked(epoch)
                .map(|_| ())
                .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle))
        });
        #[cfg(feature = "execution-diagnostics")]
        if let Err(error) = &result {
            eprintln!(
                "[VJ_NATIVE_VALUE_SWEEP_FAILURE] arena={} live={} active={:?} error={error:?}",
                self.native_values.arena_id(),
                self.native_values.live_len(),
                self.diagnostics.active_native_function,
            );
        }
        #[cfg(feature = "execution-diagnostics")]
        {
            self.diagnostics.native_value_sweeps += 1;
            let elapsed_ns = sweep_started.elapsed().as_nanos();
            self.diagnostics.native_value_sweep_ns += elapsed_ns;
            if let Some(active) = self.diagnostics.active_native_function {
                let timing = self
                    .diagnostics
                    .native_task_function_times
                    .entry(active)
                    .or_default();
                timing.native_value_sweeps += 1;
                timing.native_value_sweep_ns += elapsed_ns;
            }
        }
        result
    }

    fn with_runtime_graph_workspace<R>(
        &mut self,
        run: impl FnOnce(&mut Self, &mut RuntimeGraphMarkWorkspace) -> Result<R, RuntimeError>,
    ) -> Result<R, RuntimeError> {
        let mut workspace = std::mem::take(&mut self.runtime_graph_workspace);
        workspace.clear();
        let result = run(self, &mut workspace);
        workspace.clear();
        self.runtime_graph_workspace = workspace;
        result
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn native_safepoint_collection_due(&self, pending_heap_allocations: usize) -> bool {
        self.native_values.collection_due()
            || self.tasks.collection_due()
            || self
                .heap
                .live_len()
                .saturating_add(pending_heap_allocations)
                >= self.next_heap_collection_at
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn maybe_collect_runtime_at_native_safepoint(
        &mut self,
        pending_heap_allocations: usize,
    ) -> Result<bool, RuntimeError> {
        self.maybe_collect_runtime_at_safepoint(None, pending_heap_allocations)
    }

    #[cfg(any(feature = "solution-native-baseline",))]
    pub(crate) fn decode_native_heap_value_at(
        &self,
        value: crate::native_abi::VjValue,
        site: &'static str,
    ) -> Result<RuntimeValue, RuntimeError> {
        #[cfg(feature = "execution-diagnostics")]
        let sampled = {
            let mut sites = self.diagnostics.native_heap_decode_sites.borrow_mut();
            let site_stats = sites.entry(site).or_default();
            site_stats.calls += 1;
            site_stats.calls % 64 == 0
        };
        #[cfg(feature = "execution-diagnostics")]
        let started = sampled.then(diagnostic_thread_cpu_now);
        #[cfg(feature = "execution-diagnostics")]
        let mut stats = NativeHeapDecodeSiteStats::default();
        let result = (|| {
            #[cfg(feature = "execution-diagnostics")]
            let normalize_started = sampled.then(diagnostic_thread_cpu_now);
            let handle = self
                .native_values
                .normalize(value)
                .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle));
            #[cfg(feature = "execution-diagnostics")]
            if let Some(started) = normalize_started {
                stats.normalize_ns += diagnostic_thread_cpu_elapsed_ns(started);
            }
            let handle = handle?;

            #[cfg(feature = "execution-diagnostics")]
            let struct_probe_started = sampled.then(diagnostic_thread_cpu_now);
            let native_struct = self
                .native_values
                .native_struct_ref(handle)
                .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle));
            #[cfg(feature = "execution-diagnostics")]
            if let Some(started) = struct_probe_started {
                stats.struct_probe_ns += diagnostic_thread_cpu_elapsed_ns(started);
            }
            let native_struct = native_struct?;
            if let Some(native_struct) = native_struct {
                #[cfg(feature = "execution-diagnostics")]
                {
                    stats.struct_hits += 1;
                }
                #[cfg(feature = "execution-diagnostics")]
                let phase_started = sampled.then(diagnostic_thread_cpu_now);
                let decoded = (|| {
                    let (declaration, type_arguments) =
                        match self.program.types().get(native_struct.type_id) {
                            Ok(TypeKind::Nominal {
                                declaration,
                                arguments,
                            }) => (*declaration, shared_type_arguments(arguments)),
                            _ => {
                                return Err(RuntimeError::global(
                                    RuntimeErrorKind::InvalidStructValue,
                                ));
                            }
                        };
                    let mut decoded_fields = Vec::with_capacity(native_struct.fields.len());
                    for field in &native_struct.fields {
                        #[cfg(feature = "execution-diagnostics")]
                        if field.value.is_nullable_heap_handle_sentinel() {
                            eprintln!(
                                "[VJ_NATIVE_NULL_STRUCT_FIELD] struct={declaration:?} field={} type={:?}",
                                field.name,
                                self.program.types().get(field.ty),
                            );
                        }
                        let value = crate::native_baseline::decode_native_typed_value(
                            field.value,
                            field.ty,
                            self,
                            self.program,
                        )?;
                        decoded_fields.push((field.name.clone(), value));
                    }
                    Ok(RuntimeValue::Struct {
                        declaration,
                        type_arguments,
                        fields: Arc::from(decoded_fields),
                    })
                })();
                #[cfg(feature = "execution-diagnostics")]
                if let Some(phase_started) = phase_started {
                    stats.struct_materialize_ns += diagnostic_thread_cpu_elapsed_ns(phase_started);
                }
                return decoded;
            }

            #[cfg(feature = "execution-diagnostics")]
            let array_probe_started = sampled.then(diagnostic_thread_cpu_now);
            let native_array = self
                .native_values
                .native_array_snapshot(handle)
                .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle));
            #[cfg(feature = "execution-diagnostics")]
            if let Some(started) = array_probe_started {
                stats.array_probe_ns += diagnostic_thread_cpu_elapsed_ns(started);
            }
            let native_array = native_array?;
            if let Some((element_type, array)) = native_array {
                #[cfg(feature = "execution-diagnostics")]
                {
                    stats.array_hits += 1;
                }
                #[cfg(feature = "execution-diagnostics")]
                let phase_started = sampled.then(diagnostic_thread_cpu_now);
                let decoded = (|| {
                    let mut decoded = Vec::with_capacity(array.len());
                    for value in array.iter() {
                        decoded.push(crate::native_baseline::decode_native_typed_value(
                            *value,
                            element_type,
                            self,
                            self.program,
                        )?);
                    }
                    Ok(RuntimeValue::Array(Arc::new(decoded)))
                })();
                #[cfg(feature = "execution-diagnostics")]
                if let Some(phase_started) = phase_started {
                    stats.array_materialize_ns += diagnostic_thread_cpu_elapsed_ns(phase_started);
                }
                return decoded;
            }

            #[cfg(feature = "execution-diagnostics")]
            let runtime_lookup_started = sampled.then(diagnostic_thread_cpu_now);
            let runtime_value = self
                .native_values
                .get(handle)
                .cloned()
                .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle));
            #[cfg(feature = "execution-diagnostics")]
            if let Some(started) = runtime_lookup_started {
                stats.runtime_lookup_ns += diagnostic_thread_cpu_elapsed_ns(started);
                if runtime_value.is_ok() {
                    stats.runtime_hits += 1;
                }
            }
            runtime_value
        })();
        #[cfg(feature = "execution-diagnostics")]
        {
            let mut sites = self.diagnostics.native_heap_decode_sites.borrow_mut();
            let total = sites.entry(site).or_default();
            total.struct_hits += stats.struct_hits;
            total.array_hits += stats.array_hits;
            total.runtime_hits += stats.runtime_hits;
            if let Some(started) = started {
                stats.total_ns = diagnostic_thread_cpu_elapsed_ns(started);
                total.sampled_calls += 1;
                total.total_ns += stats.total_ns;
                total.normalize_ns += stats.normalize_ns;
                total.struct_probe_ns += stats.struct_probe_ns;
                total.struct_materialize_ns += stats.struct_materialize_ns;
                total.array_probe_ns += stats.array_probe_ns;
                total.array_materialize_ns += stats.array_materialize_ns;
                total.runtime_lookup_ns += stats.runtime_lookup_ns;
            }
        }
        #[cfg(not(feature = "execution-diagnostics"))]
        let _ = site;
        result
    }

    #[cfg(any())]
    pub(crate) fn encode_native_heap_value(
        &mut self,
        value: RuntimeValue,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        self.native_values
            .insert(value)
            .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle))
    }

    #[cfg(any())]
    pub(crate) fn value_matches_type(
        &self,
        types: &TypeStore,
        value: &RuntimeValue,
        ty: TypeId,
    ) -> bool {
        runtime_value_matches_type(types, &self.tasks, value, ty)
    }

    #[cfg(any(feature = "solution-native-baseline",))]
    fn normalize_native_heap_handle(
        &self,
        value: crate::native_abi::VjValue,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        self.native_values
            .normalize(value)
            .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle))
    }

    #[cfg(any(feature = "solution-native-baseline",))]
    pub(crate) fn end_native_safepoint(&mut self) -> Result<(), RuntimeError> {
        self.active_native_roots
            .pop()
            .map(|_| ())
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidControlFlow))
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn create_native_task(
        &mut self,
        function: &'program TypedCfgFunction,
        argument_count: usize,
        capture_count: usize,
        activation: crate::native_baseline::NativeActivation,
        entry: crate::native_abi::VjNativeStepFn,
        call_result: bool,
        deferred_child: bool,
    ) -> Result<TaskId, RuntimeError> {
        if function.asynchronous == call_result {
            return Err(RuntimeError::at(
                function.module,
                UNKNOWN_SPAN,
                RuntimeErrorKind::InvalidControlFlow,
            ));
        }
        if argument_count != function.parameters.len() {
            return Err(RuntimeError::at(
                function.module,
                UNKNOWN_SPAN,
                RuntimeErrorKind::ArgumentCount,
            ));
        }
        if capture_count != function.captures.len() {
            return Err(RuntimeError::at(
                function.module,
                UNKNOWN_SPAN,
                RuntimeErrorKind::InvalidControlFlow,
            ));
        }
        let identity = function_identity(function)
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidControlFlow))?;
        let registered = self.function_by_identity(identity);
        if !registered.is_some_and(|registered| std::ptr::eq(registered, function)) {
            return Err(RuntimeError::global(RuntimeErrorKind::MissingFunction));
        }
        let result_type = function
            .result
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidControlFlow))?;
        let task = self.tasks.insert(RuntimeTask {
            function: Some(identity),
            result_type,
            continuation: Some(TaskContinuation::Native {
                activation,
                entry: Some(entry),
            }),
            state: RuntimeTaskState::Runnable,
            waiting_on: None,
            waiters: Vec::new(),
            cancellation_scope: self.active_cancellation_scope.clone(),
        });
        #[cfg(feature = "execution-diagnostics")]
        if deferred_child {
            self.note_native_async_call_edge(identity);
        }
        Ok(task)
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn take_native_activation(
        &mut self,
        slot_count: usize,
        argument_count: usize,
        cancellation_resume_states: std::sync::Arc<HashMap<u32, u32>>,
        slot_tags: std::sync::Arc<[u32]>,
    ) -> crate::native_baseline::NativeActivation {
        self.native_activation_pool.take(
            slot_count,
            argument_count,
            cancellation_resume_states,
            slot_tags,
        )
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn recycle_native_activation(
        &mut self,
        activation: crate::native_baseline::NativeActivation,
    ) {
        self.native_activation_pool.recycle(activation);
    }

    /// Register an async callee that is already executing on the current
    /// interpreter activation stack. Its frame remains owned by the dispatcher
    /// until it suspends; at that point the scheduler stores it in this task.
    fn create_running_interpreted_task(
        &mut self,
        function: &'program TypedCfgFunction,
        cancellation_scope: Option<CancellationScope>,
        bindings: &RuntimeTypeBindings,
    ) -> Result<TaskId, RuntimeError> {
        if !function.asynchronous {
            return Err(RuntimeError::at(
                function.module,
                UNKNOWN_SPAN,
                RuntimeErrorKind::InvalidControlFlow,
            ));
        }
        let identity = function_identity(function)
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidControlFlow))?;
        let registered = self.function_by_identity(identity);
        if !registered.is_some_and(|registered| std::ptr::eq(registered, function)) {
            return Err(RuntimeError::global(RuntimeErrorKind::MissingFunction));
        }
        let result_type = function
            .result
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidControlFlow))?;
        let result_type = bindings.resolve(self.program.types(), result_type);
        Ok(self.tasks.insert(RuntimeTask {
            function: Some(identity),
            result_type,
            continuation: None,
            state: RuntimeTaskState::Running,
            waiting_on: None,
            waiters: Vec::new(),
            cancellation_scope,
        }))
    }

    /// Settle a task exactly once and make any interpreter continuations
    /// waiting on it runnable under this owner. The execution backend reports
    /// the outcome; it does not manipulate waiter state directly.
    fn settle_task(&mut self, task: TaskId, outcome: Result<RuntimeValue, RuntimeError>) {
        self.settle_task_with_native_value(task, outcome.map(Some), None);
    }

    fn settle_task_with_native_value(
        &mut self,
        task: TaskId,
        outcome: Result<Option<RuntimeValue>, RuntimeError>,
        native_value: NativeTaskSettlementValue,
    ) {
        #[cfg(feature = "solution-native-baseline")]
        let native_result_type = self.tasks.get(task).map(|record| record.result_type);
        let (waiters, continuation) = {
            let Some(record) = self.tasks.get_mut(task) else {
                return;
            };
            if !matches!(
                record.state,
                RuntimeTaskState::Pending
                    | RuntimeTaskState::Runnable
                    | RuntimeTaskState::Running
                    | RuntimeTaskState::Waiting
            ) {
                return;
            }
            record.state = match &outcome {
                Ok(Some(value)) => RuntimeTaskState::Fulfilled(value.clone()),
                #[cfg(feature = "solution-native-baseline")]
                Ok(None) => native_value
                    .map(RuntimeTaskState::FulfilledNative)
                    .unwrap_or_else(|| {
                        RuntimeTaskState::Failed(RuntimeError::global(
                            RuntimeErrorKind::InvalidControlFlow,
                        ))
                    }),
                #[cfg(not(feature = "solution-native-baseline"))]
                Ok(None) => RuntimeTaskState::Failed(RuntimeError::global(
                    RuntimeErrorKind::InvalidControlFlow,
                )),
                Err(error) => RuntimeTaskState::Failed(error.clone()),
            };
            let continuation = record.continuation.take();
            record.waiting_on = None;
            (std::mem::take(&mut record.waiters), continuation)
        };
        #[cfg(feature = "solution-native-baseline")]
        if let Some(TaskContinuation::Native { activation, .. }) = continuation {
            self.recycle_native_activation(activation);
        }
        if let Some(settlements) = self.callback_task_settlements.as_mut() {
            settlements.push_back(task);
        }
        #[cfg(feature = "solution-native-baseline")]
        let native_waiter_exists = waiters.iter().any(|waiter| {
            self.tasks.get(*waiter).is_some_and(|record| {
                matches!(&record.state, RuntimeTaskState::Waiting)
                    && record.waiting_on == Some(task)
                    && matches!(&record.continuation, Some(TaskContinuation::Native { .. }))
            })
        });
        #[cfg(feature = "solution-native-baseline")]
        let native_outcome =
            native_result_type
                .filter(|_| native_waiter_exists)
                .map(|result_type| match &outcome {
                    Ok(Some(value)) => {
                        let sweep = if let Some(native_value) = native_value {
                            self.sweep_native_values_if_due_with_roots(&[native_value])
                        } else {
                            self.sweep_native_values_if_due()
                        };
                        sweep.and_then(|()| match native_value {
                            Some(native_value) => Ok(native_value),
                            None => crate::native_baseline::encode_native_resume_value(
                                self,
                                value.clone(),
                                result_type,
                                self.program,
                                "native-task-settlement",
                            ),
                        })
                    }
                    Ok(None) => native_value
                        .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidControlFlow))
                        .and_then(|value| {
                            self.sweep_native_values_if_due_with_roots(&[value])?;
                            Ok(value)
                        }),
                    Err(error) => Err(error.clone()),
                });
        #[cfg(feature = "solution-native-baseline")]
        let interpreted_outcome = waiters
            .iter()
            .any(|waiter| {
                self.tasks.get(*waiter).is_some_and(|record| {
                    matches!(record.continuation, Some(TaskContinuation::Interpreted(_)))
                })
            })
            .then(|| match &outcome {
                Ok(Some(value)) => Ok(value.clone()),
                Ok(None) => native_value
                    .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidControlFlow))
                    .and_then(|value| {
                        crate::native_baseline::decode_native_result(
                            self.program,
                            self,
                            value,
                            native_result_type.ok_or_else(|| {
                                RuntimeError::global(RuntimeErrorKind::InvalidControlFlow)
                            })?,
                        )
                    }),
                Err(error) => Err(error.clone()),
            });
        for waiter in waiters {
            let Some(record) = self.tasks.get_mut(waiter) else {
                continue;
            };
            if !matches!(&record.state, RuntimeTaskState::Waiting)
                || record.waiting_on != Some(task)
            {
                continue;
            }
            let Some(continuation) = record.continuation.as_mut() else {
                continue;
            };
            match continuation {
                TaskContinuation::Interpreted(frame) => {
                    #[cfg(feature = "solution-native-baseline")]
                    if let Some(outcome) = &interpreted_outcome {
                        frame.resume_value = Some(outcome.clone());
                    }
                    #[cfg(not(feature = "solution-native-baseline"))]
                    {
                        frame.resume_value = Some(outcome.clone().map(|value| {
                            value.expect("interpreter settlement always carries its value")
                        }));
                    }
                }
                #[cfg(feature = "solution-native-baseline")]
                TaskContinuation::Native { activation, .. } => {
                    if let Some(encoded) = &native_outcome {
                        activation.set_encoded_resume_outcome(encoded.clone());
                    } else {
                        let runtime_outcome =
                            interpreted_outcome.as_ref().cloned().unwrap_or_else(|| {
                                outcome.clone().map(|value| {
                                    value.expect("native waiter settlement carries its value")
                                })
                            });
                        activation.set_resume_outcome(runtime_outcome);
                    }
                }
            }
            record.waiting_on = None;
            record.state = RuntimeTaskState::Runnable;
            self.ready.push_back(waiter);
        }
        #[cfg(not(feature = "solution-native-baseline"))]
        let _ = native_value;
    }

    fn settled_task_result(&self, task: TaskId) -> Option<Result<RuntimeValue, RuntimeError>> {
        let record = self.tasks.get(task)?;
        match &record.state {
            RuntimeTaskState::Fulfilled(value) => Some(Ok(value.clone())),
            #[cfg(feature = "solution-native-baseline")]
            RuntimeTaskState::FulfilledNative(value) => {
                Some(crate::native_baseline::decode_native_result(
                    self.program,
                    self,
                    *value,
                    record.result_type,
                ))
            }
            RuntimeTaskState::Failed(error) => Some(Err(error.clone())),
            RuntimeTaskState::Pending
            | RuntimeTaskState::Runnable
            | RuntimeTaskState::Running
            | RuntimeTaskState::Waiting => None,
        }
    }

    /// Begin draining the shared ready queue. A reentrant pump leaves the
    /// active scheduler in control so host callbacks cannot advance tasks
    /// recursively.
    fn begin_scheduler(&mut self) -> bool {
        if self.scheduler_running {
            return false;
        }
        self.scheduler_running = true;
        true
    }

    fn next_ready_task(&mut self) -> Option<TaskId> {
        self.ready.pop_front()
    }

    fn finish_scheduler(&mut self) {
        self.scheduler_running = false;
    }

    /// Invoke a checked host capability while retaining one shared owner for
    /// task, heap, callback, and cancellation state. Native and interpreted
    /// callers use this same dispatch boundary.
    #[cfg(feature = "execution-diagnostics")]
    pub(crate) fn record_native_code_invoke_time(&mut self, elapsed_ns: u128) {
        self.diagnostics.native_code_invoke_ns += elapsed_ns;
    }

    #[cfg(feature = "execution-diagnostics")]
    pub(crate) fn note_native_task_creation(
        &mut self,
        elapsed_ns: u128,
        phases: NativeTaskCreationTimes,
        deferred_child: bool,
        thread_cpu_ns: u128,
    ) {
        let counters = &mut self.diagnostics;
        counters.native_task_creates += 1;
        counters.native_task_create_boundary_ns += elapsed_ns;
        counters.native_task_argument_decode_ns += phases.argument_decode_ns;
        counters.native_task_activation_setup_ns += phases.activation_setup_ns;
        counters.native_task_record_insert_ns += phases.record_insert_ns;
        counters.native_task_initial_execution_ns += phases.initial_execution_ns;
        counters.native_task_safepoint_cleanup_ns += phases.safepoint_cleanup_ns;
        counters.native_task_result_encode_ns += phases.result_encode_ns;
        if deferred_child {
            counters.native_deferred_task_creates += 1;
            counters.native_deferred_task_create_cpu_ns += thread_cpu_ns;
        }
    }

    #[cfg(feature = "execution-diagnostics")]
    fn note_interpreted_async_child_setup(
        &mut self,
        caller: CfgFunctionIdentity,
        callee: CfgFunctionIdentity,
        thread_cpu_ns: u128,
    ) {
        *self
            .diagnostics
            .interpreted_async_child_edges
            .entry((caller, callee))
            .or_default() += 1;
        self.diagnostics.interpreted_async_child_setup_cpu_ns += thread_cpu_ns;
    }

    #[cfg(feature = "execution-diagnostics")]
    fn note_native_async_call_edge(&mut self, callee: CfgFunctionIdentity) {
        if let Some(caller) = self.diagnostics.active_native_function {
            *self
                .diagnostics
                .native_async_call_edges
                .entry((caller, callee))
                .or_default() += 1;
        }
    }

    pub(crate) fn call_host(
        &mut self,
        host: &mut dyn HostFunctions,
        types: &TypeStore,
        function: ResolvedValue,
        arguments: &[RuntimeValue],
        result_type: Option<TypeId>,
    ) -> Result<RuntimeValue, String> {
        #[cfg(feature = "execution-diagnostics")]
        let host_call_site = match function {
            ResolvedValue::Module(ModuleBinding::HostFunction(id)) => {
                Some((id.module().index(), id.ordinal()))
            }
            _ => None,
        };
        #[cfg(feature = "execution-diagnostics")]
        {
            self.diagnostics.host_calls += 1;
            if let Some(site) = host_call_site {
                *self.diagnostics.host_call_sites.entry(site).or_default() += 1;
            }
            if let Some(active) = self.diagnostics.active_native_function {
                self.diagnostics
                    .native_task_function_times
                    .entry(active)
                    .or_default()
                    .host_calls += 1;
            }
        }
        let mut context = HostCallContext {
            program: Some(self.program),
            tasks: &mut self.tasks,
            types,
            heap: &self.heap,
            closure_roots: &mut self.external_closure_roots,
            callbacks: &mut self.callbacks,
            callback_queues: Some(&mut self.callback_queues),
            created: Vec::new(),
            cancellation_scope: self.active_cancellation_scope.clone(),
            call_result_type: result_type,
        };
        #[cfg(feature = "execution-diagnostics")]
        let host_call_started = std::time::Instant::now();
        let result = host.call(function, arguments, &mut context);
        #[cfg(feature = "execution-diagnostics")]
        {
            let elapsed = host_call_started.elapsed().as_nanos();
            self.diagnostics.host_call_ns += elapsed;
            if let Some(site) = host_call_site {
                *self.diagnostics.host_call_site_ns.entry(site).or_default() += elapsed;
            }
            if let Some(active) = self.diagnostics.active_native_function {
                self.diagnostics
                    .native_task_function_times
                    .entry(active)
                    .or_default()
                    .host_ns += elapsed;
            }
        }
        result
    }

    #[cfg(feature = "execution-diagnostics")]
    pub(crate) fn note_native_host_adapter_call(&mut self) {
        self.diagnostics.native_host_adapter_calls += 1;
        if let Some(active) = self.diagnostics.active_native_function {
            self.diagnostics
                .native_task_function_times
                .entry(active)
                .or_default()
                .native_host_calls += 1;
        }
    }

    #[cfg(feature = "execution-diagnostics")]
    pub(crate) fn note_native_host_decode(&mut self, elapsed_ns: u128) {
        self.diagnostics.native_host_decode_ns += elapsed_ns;
        if let Some(active) = self.diagnostics.active_native_function {
            self.diagnostics
                .native_task_function_times
                .entry(active)
                .or_default()
                .native_host_decode_ns += elapsed_ns;
        }
    }

    #[cfg(feature = "execution-diagnostics")]
    pub(crate) fn note_native_host_decode_site(
        &mut self,
        module_index: u32,
        ordinal: u32,
        arguments: &[crate::native_abi::VjValue],
    ) -> bool {
        self.diagnostics
            .native_host_decode_sites
            .entry((module_index, ordinal))
            .or_default()
            .record_call(arguments)
    }

    #[cfg(feature = "execution-diagnostics")]
    pub(crate) fn note_native_host_decode_site_sample(
        &mut self,
        module_index: u32,
        ordinal: u32,
        elapsed_ns: u128,
    ) {
        self.diagnostics
            .native_host_decode_sites
            .entry((module_index, ordinal))
            .or_default()
            .record_sample(elapsed_ns);
    }

    #[cfg(feature = "execution-diagnostics")]
    pub(crate) fn note_native_host_encode(&mut self, elapsed_ns: u128) {
        self.diagnostics.native_host_encode_ns += elapsed_ns;
        if let Some(active) = self.diagnostics.active_native_function {
            self.diagnostics
                .native_task_function_times
                .entry(active)
                .or_default()
                .native_host_encode_ns += elapsed_ns;
        }
    }

    #[cfg(feature = "execution-diagnostics")]
    fn replace_active_native_function(
        &mut self,
        function: CfgFunctionIdentity,
    ) -> Option<CfgFunctionIdentity> {
        self.diagnostics.active_native_function.replace(function)
    }

    #[cfg(feature = "execution-diagnostics")]
    fn restore_active_native_function(&mut self, previous: Option<CfgFunctionIdentity>) {
        self.diagnostics.active_native_function = previous;
    }

    #[cfg(feature = "execution-diagnostics")]
    pub(crate) fn begin_native_runtime_helper_sample(&mut self, helper: &'static str) -> bool {
        let Some(active) = self.diagnostics.active_native_function else {
            return false;
        };
        let time = self
            .diagnostics
            .native_task_function_times
            .entry(active)
            .or_default()
            .native_helpers
            .entry(helper)
            .or_default();
        time.calls += 1;
        time.calls % 64 == 0
    }

    #[cfg(feature = "execution-diagnostics")]
    pub(crate) fn record_native_runtime_helper_sample(
        &mut self,
        helper: &'static str,
        elapsed_ns: u128,
    ) {
        let Some(active) = self.diagnostics.active_native_function else {
            return;
        };
        let time = self
            .diagnostics
            .native_task_function_times
            .entry(active)
            .or_default()
            .native_helpers
            .entry(helper)
            .or_default();
        time.sampled_calls += 1;
        time.sampled_elapsed_ns += elapsed_ns;
    }

    #[cfg(feature = "execution-diagnostics")]
    pub(crate) fn note_native_struct_field_site(
        &mut self,
        module: u32,
        item: u32,
        type_index: u32,
        field_index: u32,
        field_name: &str,
    ) {
        let Some(active) = self.diagnostics.active_native_function else {
            return;
        };
        *self
            .diagnostics
            .native_struct_field_sites
            .entry((
                active,
                module,
                item,
                type_index,
                field_index,
                field_name.to_owned(),
            ))
            .or_default() += 1;
    }

    #[cfg(any(feature = "solution-native-baseline", feature = "solution-tiered-jit",))]
    pub(crate) fn encode_native_task(
        &self,
        task: TaskId,
    ) -> Result<crate::native_abi::VjValue, RuntimeError> {
        self.tasks.encode_native_handle(task)
    }

    #[cfg(any(feature = "solution-native-baseline", feature = "solution-tiered-jit",))]
    pub(crate) fn decode_native_task(
        &self,
        value: crate::native_abi::VjValue,
    ) -> Result<TaskId, RuntimeError> {
        self.tasks.decode_native_handle(value)
    }

    #[cfg(any(feature = "solution-native-baseline", feature = "solution-tiered-jit"))]
    pub(crate) fn validate_native_await(
        &self,
        value: crate::native_abi::VjValue,
        expected_result_type: TypeId,
    ) -> Result<TaskId, RuntimeError> {
        let task = self.decode_native_task(value)?;
        let Some(record) = self.tasks.get(task) else {
            return Err(RuntimeError::global(RuntimeErrorKind::UnknownTask));
        };
        if record.result_type != expected_result_type {
            return Err(RuntimeError::global(
                RuntimeErrorKind::TaskResultTypeMismatch,
            ));
        }
        Ok(task)
    }
}

#[derive(Default)]
struct RuntimeTypeBindings(HashMap<TypeVariableId, TypeId>);

impl RuntimeTypeBindings {
    fn resolve(&self, types: &TypeStore, ty: TypeId) -> TypeId {
        if self.0.is_empty() {
            return ty;
        }
        let resolve = |child| self.resolve(types, child);
        let kind = match types.get(ty) {
            Ok(TypeKind::Variable(variable)) => return self.0.get(variable).copied().unwrap_or(ty),
            Ok(TypeKind::Array(inner)) => TypeKind::Array(resolve(*inner)),
            Ok(TypeKind::Pointer(inner)) => TypeKind::Pointer(resolve(*inner)),
            Ok(TypeKind::Optional(inner)) => TypeKind::Optional(resolve(*inner)),
            Ok(TypeKind::Task(inner)) => TypeKind::Task(resolve(*inner)),
            Ok(TypeKind::Nominal { declaration, arguments }) => TypeKind::Nominal {
                declaration: *declaration,
                arguments: arguments.iter().copied().map(resolve).collect(),
            },
            Ok(TypeKind::Union(items)) => TypeKind::Union(items.iter().copied().map(resolve).collect()),
            Ok(TypeKind::Function { parameters, result }) => TypeKind::Function {
                parameters: parameters.iter().copied().map(resolve).collect(),
                result: resolve(*result),
            },
            _ => return ty,
        };
        types.lookup(&kind).unwrap_or(ty)
    }

    fn from_call(
        types: &TypeStore,
        function: &TypedCfgFunction,
        signature: TypeId,
        caller: &Self,
    ) -> Result<Self, RuntimeError> {
        let mut bindings = Self::default();
        let Ok(TypeKind::Function { parameters, result }) = types.get(signature) else {
            return Ok(bindings);
        };
        let Some(declaration) = function.declaration else {
            return Ok(bindings);
        };
        for (parameter, actual) in function.parameters.iter().zip(parameters) {
            bindings.bind(types, declaration, parameter.ty, caller.resolve(types, *actual))?;
        }
        if let Some(declared) = function.result {
            let result = caller.resolve(types, *result);
            let actual = match (function.asynchronous, types.get(result)) {
                (true, Ok(TypeKind::Task(actual))) => *actual,
                _ => result,
            };
            bindings.bind(types, declaration, declared, actual)?;
        }
        Ok(bindings)
    }

    fn bind(
        &mut self,
        types: &TypeStore,
        owner: DeclarationId,
        declared: TypeId,
        actual: TypeId,
    ) -> Result<(), RuntimeError> {
        if declared == actual {
            return Ok(());
        }
        match (types.get(declared), types.get(actual)) {
            (Ok(TypeKind::Variable(variable)), _) if variable.owner() == owner => {
                match self.0.entry(*variable) {
                    std::collections::hash_map::Entry::Vacant(entry) => { entry.insert(actual); }
                    std::collections::hash_map::Entry::Occupied(entry) if *entry.get() != actual => {
                        return Err(RuntimeError::global(RuntimeErrorKind::ArgumentTypeMismatch));
                    }
                    _ => {}
                }
            }
            (Ok(TypeKind::Array(left)), Ok(TypeKind::Array(right)))
            | (Ok(TypeKind::Pointer(left)), Ok(TypeKind::Pointer(right)))
            | (Ok(TypeKind::Optional(left)), Ok(TypeKind::Optional(right)))
            | (Ok(TypeKind::Task(left)), Ok(TypeKind::Task(right))) => {
                self.bind(types, owner, *left, *right)?;
            }
            (Ok(TypeKind::Nominal { declaration: left, arguments: expected }),
             Ok(TypeKind::Nominal { declaration: right, arguments: actual })) if left == right => {
                for (&left, &right) in expected.iter().zip(actual) {
                    self.bind(types, owner, left, right)?;
                }
            }
            (Ok(TypeKind::Union(expected)), Ok(TypeKind::Union(actual))) => {
                for (&left, &right) in expected.iter().zip(actual) {
                    self.bind(types, owner, left, right)?;
                }
            }
            (Ok(TypeKind::Function { parameters: expected, result: left }),
             Ok(TypeKind::Function { parameters: actual, result: right })) => {
                for (&left, &right) in expected.iter().zip(actual) {
                    self.bind(types, owner, left, right)?;
                }
                self.bind(types, owner, *left, *right)?;
            }
            _ => {}
        }
        Ok(())
    }
}

/// Per-activation VM state. The dispatcher owns the active frame, parked
/// callers own their frames in `Interpreter::active_callers`, and async tasks
/// take their frame when suspended.
#[derive(Default)]
struct ExecutionFrame {
    type_bindings: RuntimeTypeBindings,
    locals: DenseLocalSlots,
    values: DenseValueSlots,
    array_iterations: HashMap<CfgBlockId, usize>,
    current: Option<CfgBlockId>,
    predecessor: Option<CfgBlockId>,
    resume_value: Option<Result<RuntimeValue, RuntimeError>>,
    pending_exception: Option<RuntimeError>,
    next_instruction: usize,
    cancellation_target: Option<CfgBlockId>,
    cancellation_unwinding: bool,
}

#[derive(Default)]
struct RecycledFramePool {
    frames: Vec<ExecutionFrame>,
    slot_count: usize,
}

impl ExecutionFrame {
    fn prepare_for(&mut self, function: &TypedCfgFunction) {
        self.type_bindings.0.clear();
        self.locals.prepare_for(function.local_count);
        self.values.prepare_for(function.value_count);
        self.array_iterations.clear();
        self.current = Some(function.entry);
        self.predecessor = None;
        self.resume_value = None;
        self.pending_exception = None;
        self.next_instruction = 0;
        self.cancellation_target = None;
        self.cancellation_unwinding = false;
    }

    fn clear_for_reuse(&mut self) {
        self.type_bindings.0.clear();
        self.locals.slots.clear();
        self.values.slots.clear();
        self.array_iterations.clear();
        self.current = None;
        self.predecessor = None;
        self.resume_value = None;
        self.pending_exception = None;
        self.next_instruction = 0;
        self.cancellation_target = None;
        self.cancellation_unwinding = false;
    }

    fn retained_slot_capacity(&self) -> usize {
        self.locals.capacity() + self.values.capacity()
    }

    fn retain_suspension_slots(&mut self, liveness: &CfgSuspensionLiveness) {
        clear_dead_slots(
            &mut self.locals.slots,
            liveness.live_slots.iter().map(|slot| slot.0),
        );
        clear_dead_slots(
            &mut self.values.slots,
            liveness.live_values.iter().map(|value| value.id.0),
        );
    }
}

// Suspension liveness records contain unique, sorted slot indices.
fn clear_dead_slots(slots: &mut [Option<RuntimeValue>], live: impl Iterator<Item = usize>) {
    let clear = |range: &mut [Option<RuntimeValue>]| {
        for slot in range.iter_mut().filter(|slot| slot.is_some()) {
            *slot = None;
        }
    };
    let mut next = 0;
    let len = slots.len();
    for slot in live.take_while(|&slot| slot < len) {
        clear(&mut slots[next..slot]);
        next = slot + 1;
    }
    clear(&mut slots[next..]);
}

/// Parked task state is owned by the execution strategy that produced it.
/// The ABI activation owns only values safe for the current native root model;
/// adding heap or task handles requires tracing those handles here first.
enum TaskContinuation {
    Interpreted(ExecutionFrame),
    #[cfg(feature = "solution-native-baseline")]
    Native {
        activation: crate::native_baseline::NativeActivation,
        entry: Option<crate::native_abi::VjNativeStepFn>,
    },
}

fn initialize_execution_frame(
    frame: &mut ExecutionFrame,
    function: &TypedCfgFunction,
    arguments: impl IntoIterator<Item = Result<RuntimeValue, RuntimeError>>,
    captures: impl IntoIterator<Item = RuntimeValue>,
) -> Result<(), RuntimeError> {
    let mut arguments = arguments.into_iter();
    let mut captures = captures.into_iter();
    if function.entry.0 >= function.blocks.len() {
        return Err(RuntimeError::at(
            function.module,
            UNKNOWN_SPAN,
            RuntimeErrorKind::InvalidControlFlow,
        ));
    }
    frame.prepare_for(function);
    for parameter in &function.parameters {
        let value = match arguments.next() {
            Some(value) => value?,
            None if parameter.has_default => continue,
            None => return Err(RuntimeError::at(function.module, UNKNOWN_SPAN, RuntimeErrorKind::ArgumentCount)),
        };
        let slot = function
            .slot_for_binding(parameter.binding)
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidControlFlow))?;
        if !frame.locals.insert(slot, value) {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
        }
    }
    if arguments.next().is_some() {
        return Err(RuntimeError::at(
            function.module,
            UNKNOWN_SPAN,
            RuntimeErrorKind::ArgumentCount,
        ));
    }
    for capture in &function.captures {
        let value = captures.next().ok_or_else(|| {
            RuntimeError::at(
                function.module,
                UNKNOWN_SPAN,
                RuntimeErrorKind::InvalidControlFlow,
            )
        })?;
        let slot = function
            .slot_for_binding(capture.binding)
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidControlFlow))?;
        if !frame.locals.insert(slot, value) {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
        }
    }
    if captures.next().is_some() {
        return Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
    }
    Ok(())
}

/// Dense function-local storage. Slot identity is assigned by typed-CFG
/// lowering, so the execution path performs no semantic binding hash lookup.
#[derive(Default)]
struct DenseLocalSlots {
    slots: Vec<Option<RuntimeValue>>,
}

impl DenseLocalSlots {
    #[cfg(test)]
    fn with_len(len: usize) -> Self {
        Self {
            slots: std::iter::repeat_with(|| None).take(len).collect(),
        }
    }

    fn get(&self, slot: LocalSlotId) -> Option<&RuntimeValue> {
        self.slots.get(slot.0)?.as_ref()
    }

    fn get_mut(&mut self, slot: LocalSlotId) -> Option<&mut RuntimeValue> {
        self.slots.get_mut(slot.0)?.as_mut()
    }

    fn set(&mut self, slot: LocalSlotId, value: RuntimeValue) -> bool {
        let Some(target) = self.slots.get_mut(slot.0) else {
            return false;
        };
        *target = Some(value);
        true
    }

    fn insert(&mut self, slot: LocalSlotId, value: RuntimeValue) -> bool {
        let Some(target) = self.slots.get_mut(slot.0) else {
            return false;
        };
        if target.is_some() {
            return false;
        }
        *target = Some(value);
        true
    }

    fn values(&self) -> impl Iterator<Item = &RuntimeValue> {
        self.slots.iter().filter_map(Option::as_ref)
    }

    fn prepare_for(&mut self, len: usize) {
        self.slots.clear();
        self.slots.resize_with(len, || None);
    }

    fn capacity(&self) -> usize {
        self.slots.capacity()
    }
}

/// Frame storage for dense SSA value identifiers. `None` is required because
/// mutually exclusive CFG blocks can define different IDs along one path.
#[derive(Default)]
struct DenseValueSlots {
    slots: Vec<Option<RuntimeValue>>,
}

impl DenseValueSlots {
    fn with_len(len: usize) -> Self {
        Self {
            slots: std::iter::repeat_with(|| None).take(len).collect(),
        }
    }

    fn get(&self, id: &CfgValueId) -> Option<&RuntimeValue> {
        self.slots.get(id.0)?.as_ref()
    }

    fn insert(&mut self, id: CfgValueId, value: RuntimeValue) -> bool {
        let Some(slot) = self.slots.get_mut(id.0) else {
            return false;
        };
        *slot = Some(value);
        true
    }

    fn remove(&mut self, id: &CfgValueId) -> Option<RuntimeValue> {
        self.slots.get_mut(id.0)?.take()
    }

    fn values(&self) -> impl Iterator<Item = &RuntimeValue> {
        self.slots.iter().filter_map(Option::as_ref)
    }

    fn prepare_for(&mut self, len: usize) {
        self.slots.clear();
        self.slots.resize_with(len, || None);
    }

    fn capacity(&self) -> usize {
        self.slots.capacity()
    }
}

impl<const N: usize> From<[(CfgValueId, RuntimeValue); N]> for DenseValueSlots {
    fn from(values: [(CfgValueId, RuntimeValue); N]) -> Self {
        let slot_count = values
            .iter()
            .map(|(id, _)| id.0)
            .max()
            .map_or(0, |max_id| max_id + 1);
        let mut slots = Self::with_len(slot_count);
        for (id, value) in values {
            assert!(slots.insert(id, value));
        }
        slots
    }
}

#[cfg(test)]
mod dense_value_slot_tests {
    use super::DenseValueSlots;
    use crate::cfg_ir::CfgValueId;
    use crate::execution::RuntimeValue;

    #[test]
    fn dense_slots_address_values_by_id_and_clear_dead_slots() {
        crate::isolate_test!(
            dense_slots_address_values_by_id_and_clear_dead_slots,
            __isolated_body_dense_slots_address_values_by_id_and_clear_dead_slots
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_dense_slots_address_values_by_id_and_clear_dead_slots() {
        let mut slots = DenseValueSlots::with_len(3);
        assert!(slots.get(&CfgValueId(1)).is_none());
        assert!(slots.insert(CfgValueId(1), RuntimeValue::Integer(17)));
        assert!(slots.insert(CfgValueId(2), RuntimeValue::Integer(23)));
        assert!(!slots.insert(CfgValueId(3), RuntimeValue::Integer(31)));
        assert_eq!(slots.get(&CfgValueId(1)), Some(&RuntimeValue::Integer(17)));
        super::clear_dead_slots(&mut slots.slots, [0, 2].into_iter());
        assert!(slots.get(&CfgValueId(1)).is_none());
        assert_eq!(slots.get(&CfgValueId(2)), Some(&RuntimeValue::Integer(23)));
        assert_eq!(
            slots.remove(&CfgValueId(2)),
            Some(RuntimeValue::Integer(23))
        );
    }
}

/// A suspended synchronous caller. The currently executing frame remains a
/// direct dispatch-loop value; caller frames live here while a child runs.
struct ActiveCaller<'program> {
    function: &'program TypedCfgFunction,
    frame: ExecutionFrame,
    result: Option<CfgValue>,
    module: ModuleId,
    source: Span,
    continuation: CallerContinuation,
}

enum CallerContinuation {
    Synchronous,
    AsyncCall {
        child_task: TaskId,
        parent_task: Option<TaskId>,
        parent_scope: Option<CancellationScope>,
        resume_base_callers: usize,
    },
}

enum NestedTaskSuspension {
    Resume(ExecutionFrame),
    Parked,
}

enum FrameOutcome<'program> {
    Returned(RuntimeValue),
    StartAsyncCall {
        caller_function: &'program TypedCfgFunction,
        function: &'program TypedCfgFunction,
        arguments: Vec<RuntimeValue>,
        captures: Vec<RuntimeValue>,
        type_bindings: RuntimeTypeBindings,
        result: CfgValue,
        module: ModuleId,
        source: Span,
    },
    Suspended {
        function: &'program TypedCfgFunction,
        task: RuntimeValue,
        result_type: TypeId,
        block: CfgBlockId,
    },
}

enum RuntimeRoot<'value> {
    Value(&'value RuntimeValue),
    Task(TaskId),
    Heap(HeapId),
    #[cfg(feature = "solution-native-baseline")]
    NativeValue(crate::native_abi::VjValue),
}

#[derive(Default)]
struct RuntimeGraphMarkWorkspace {
    pending: Vec<RuntimeGraphWork>,
    marked_tasks: Vec<u8>,
    marked_heap: Vec<u8>,
}

impl RuntimeGraphMarkWorkspace {
    fn clear(&mut self) {
        self.pending.clear();
    }

    fn prepare_marks(&mut self, task_slots: usize, heap_slots: usize) {
        self.marked_tasks.resize(task_slots, 0);
        self.marked_tasks.fill(0);
        self.marked_heap.resize(heap_slots, 0);
        self.marked_heap.fill(0);
    }
}

enum RuntimeGraphWork {
    Task(TaskId),
    Heap(HeapId),
    #[cfg(feature = "solution-native-baseline")]
    NativeValue(crate::native_abi::VjValue),
    #[cfg(feature = "solution-native-baseline")]
    NativeSlot(u32),
}

#[cfg(feature = "solution-native-baseline")]
type NativeCollectionRoot = crate::native_abi::VjValue;
#[cfg(not(feature = "solution-native-baseline"))]
type NativeCollectionRoot = ();

#[derive(Clone, Debug, PartialEq)]
enum RuntimeClosureCaptures {
    Interpreter(Vec<RuntimeValue>),
    #[cfg(feature = "solution-native-baseline")]
    Native(std::sync::Arc<[crate::native_abi::VjValue]>),
}

#[derive(Clone, Debug, PartialEq)]
enum RuntimeHeapObject {
    Cell(RuntimeValue),
    Closure {
        code: ClosureCodeId,
        captures: RuntimeClosureCaptures,
    },
}

#[derive(Clone)]
enum RuntimeTaskState {
    Pending,
    Runnable,
    Running,
    Waiting,
    Fulfilled(RuntimeValue),
    #[cfg(feature = "solution-native-baseline")]
    FulfilledNative(crate::native_abi::VjValue),
    Failed(RuntimeError),
}

impl RuntimeTaskState {
    fn is_terminal(&self) -> bool {
        matches!(self, Self::Fulfilled(_) | Self::Failed(_)) || {
            #[cfg(feature = "solution-native-baseline")]
            {
                matches!(self, Self::FulfilledNative(_))
            }
            #[cfg(not(feature = "solution-native-baseline"))]
            {
                false
            }
        }
    }
}

struct RuntimeTask {
    function: Option<CfgFunctionIdentity>,
    result_type: TypeId,
    continuation: Option<TaskContinuation>,
    state: RuntimeTaskState,
    waiting_on: Option<TaskId>,
    waiters: Vec<TaskId>,
    cancellation_scope: Option<CancellationScope>,
}

#[cfg(feature = "solution-native-baseline")]
type NativeTaskSettlementValue = Option<crate::native_abi::VjValue>;
#[cfg(not(feature = "solution-native-baseline"))]
type NativeTaskSettlementValue = Option<()>;

fn function_identity(function: &TypedCfgFunction) -> Option<CfgFunctionIdentity> {
    CfgFunctionIdentity::of(function)
}

struct TaskArena {
    id: u32,
    slots: Vec<TaskSlot>,
    free_slots: Vec<usize>,
    external_roots: HashMap<TaskId, usize>,
    live_count: usize,
    allocations_since_collection: usize,
    next_collection_allocation_threshold: usize,
}

#[derive(Default)]
struct TaskSlot {
    generation: u32,
    task: Option<RuntimeTask>,
    retired: bool,
}

impl TaskArena {
    fn new() -> Result<Self, RuntimeError> {
        let id = NEXT_TASK_ARENA_ID
            .fetch_update(Ordering::Relaxed, Ordering::Relaxed, |current| {
                current.checked_add(1)
            })
            .map_err(|_| RuntimeError::global(RuntimeErrorKind::TaskArenaIdExhausted))?;
        Ok(Self {
            id,
            slots: Vec::new(),
            free_slots: Vec::new(),
            external_roots: HashMap::new(),
            live_count: 0,
            allocations_since_collection: 0,
            next_collection_allocation_threshold: TASK_COLLECTION_ALLOCATION_INTERVAL,
        })
    }

    fn insert(&mut self, task: RuntimeTask) -> TaskId {
        self.allocations_since_collection = self.allocations_since_collection.saturating_add(1);
        self.live_count = self.live_count.saturating_add(1);
        let slot = if let Some(slot) = self.free_slots.pop() {
            slot
        } else {
            let slot = self.slots.len();
            self.slots.push(TaskSlot::default());
            slot
        };
        let task_slot = &mut self.slots[slot];
        debug_assert!(!task_slot.retired && task_slot.task.is_none());
        task_slot.task = Some(task);
        TaskId {
            arena: self.id,
            slot,
            generation: task_slot.generation,
        }
    }

    fn get(&self, id: TaskId) -> Option<&RuntimeTask> {
        if id.arena != self.id {
            return None;
        }
        let slot = self.slots.get(id.slot)?;
        (slot.generation == id.generation)
            .then_some(slot.task.as_ref())
            .flatten()
    }

    fn mark_for_collection(
        &self,
        id: TaskId,
        marks: &mut [u8],
    ) -> Result<Option<&RuntimeTask>, RuntimeError> {
        let task = self
            .get(id)
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::UnknownTask))?;
        let Some(mark) = marks.get_mut(id.slot) else {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
        };
        if *mark != 0 {
            return Ok(None);
        }
        *mark = 1;
        Ok(Some(task))
    }

    fn get_mut(&mut self, id: TaskId) -> Option<&mut RuntimeTask> {
        if id.arena != self.id {
            return None;
        }
        let slot = self.slots.get_mut(id.slot)?;
        (slot.generation == id.generation)
            .then_some(slot.task.as_mut())
            .flatten()
    }

    #[cfg(any(feature = "solution-native-baseline", feature = "solution-tiered-jit",))]
    fn encode_native_handle(&self, id: TaskId) -> Result<crate::native_abi::VjValue, RuntimeError> {
        if self.get(id).is_none() {
            return Err(RuntimeError::global(RuntimeErrorKind::UnknownTask));
        }
        let slot = u32::try_from(id.slot)
            .map_err(|_| RuntimeError::global(RuntimeErrorKind::UnknownTask))?;
        Ok(crate::native_abi::VjValue {
            tag: crate::native_abi::VJ_VALUE_TASK_HANDLE,
            auxiliary: self.id,
            payload: (u64::from(id.generation) << 32) | u64::from(slot),
        })
    }

    #[cfg(any(feature = "solution-native-baseline", feature = "solution-tiered-jit",))]
    fn decode_native_handle(
        &self,
        value: crate::native_abi::VjValue,
    ) -> Result<TaskId, RuntimeError> {
        if value.tag != crate::native_abi::VJ_VALUE_TASK_HANDLE || value.auxiliary != self.id {
            return Err(RuntimeError::global(RuntimeErrorKind::UnknownTask));
        }
        let task = TaskId {
            arena: self.id,
            slot: (value.payload as u32) as usize,
            generation: (value.payload >> 32) as u32,
        };
        self.get(task)
            .map(|_| task)
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::UnknownTask))
    }

    fn ids(&self) -> impl Iterator<Item = TaskId> + '_ {
        self.slots.iter().enumerate().filter_map(|(slot, entry)| {
            entry.task.as_ref().map(|_| TaskId {
                arena: self.id,
                slot,
                generation: entry.generation,
            })
        })
    }

    fn collection_due(&self) -> bool {
        self.allocations_since_collection >= self.next_collection_allocation_threshold
    }

    fn reset_collection_budget(&mut self) {
        self.allocations_since_collection = 0;
        self.next_collection_allocation_threshold =
            (self.live_count / 4).max(TASK_COLLECTION_ALLOCATION_INTERVAL);
    }

    fn release(&mut self, id: TaskId) -> bool {
        if id.arena != self.id {
            return false;
        }
        let Some(slot) = self.slots.get_mut(id.slot) else {
            return false;
        };
        if slot.generation != id.generation || slot.task.is_none() {
            return false;
        }
        self.external_roots.remove(&id);
        slot.task = None;
        self.live_count = self.live_count.saturating_sub(1);
        if let Some(generation) = slot.generation.checked_add(1) {
            slot.generation = generation;
            self.free_slots.push(id.slot);
        } else {
            slot.retired = true;
        }
        true
    }

    fn close_terminal(&self, id: TaskId) -> bool {
        self.get(id).is_some_and(|task| task.state.is_terminal())
    }

    fn retain_external(&mut self, id: TaskId) -> Result<(), RuntimeError> {
        if self.get(id).is_none() {
            return Err(RuntimeError::global(RuntimeErrorKind::UnknownTask));
        }
        let roots = self.external_roots.entry(id).or_default();
        *roots = roots
            .checked_add(1)
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::TaskRootCountOverflow))?;
        Ok(())
    }

    fn release_external(&mut self, id: TaskId) -> Result<(), RuntimeError> {
        let Some(roots) = self.external_roots.get_mut(&id) else {
            return Err(RuntimeError::global(
                RuntimeErrorKind::TaskNotExternallyRooted,
            ));
        };
        *roots -= 1;
        if *roots == 0 {
            self.external_roots.remove(&id);
        }
        Ok(())
    }
}

#[derive(Clone)]
enum InitializationState {
    Uninitialized,
    Running,
    Initialized,
    Failed(RuntimeError),
}

impl<'program> ExecutionState<'program> {
    fn collect_unreachable_runtime_at_safepoint(
        &mut self,
        current_frame: Option<&ExecutionFrame>,
    ) -> Result<(usize, usize), RuntimeError> {
        self.with_runtime_graph_workspace(|state, workspace| {
            #[cfg(feature = "solution-native-baseline")]
            let epoch = state.mark_runtime_graph(current_frame, workspace, &[])?;
            #[cfg(not(feature = "solution-native-baseline"))]
            let epoch = state.mark_runtime_graph(current_frame, workspace, &[])?;
            #[cfg(feature = "solution-native-baseline")]
            {
                #[cfg(feature = "execution-diagnostics")]
                {
                    state.diagnostics.native_value_runtime_gc_sweeps += 1;
                    state
                        .native_values
                        .set_diagnostic_active_function(state.diagnostics.active_native_function);
                }
                state
                    .native_values
                    .sweep_marked(epoch)
                    .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle))?;
            }
            #[cfg(not(feature = "solution-native-baseline"))]
            let _ = epoch;
            let reclaimed_heap = state
                .heap
                .sweep_marked_slots(&workspace.marked_heap)
                .map_err(heap_error)?;
            let unreachable = state
                .tasks
                .ids()
                .filter(|id| {
                    workspace
                        .marked_tasks
                        .get(id.slot)
                        .is_none_or(|marked| *marked == 0)
                        && state
                            .tasks
                            .get(*id)
                            .is_some_and(|task| task.state.is_terminal())
                })
                .collect::<Vec<_>>();
            let reclaimed_tasks = unreachable
                .into_iter()
                .filter(|id| state.tasks.release(*id))
                .count();
            state.tasks.reset_collection_budget();
            #[cfg(test)]
            {
                state.runtime_heap_collections = state.runtime_heap_collections.saturating_add(1);
                state.runtime_heap_objects_reclaimed = state
                    .runtime_heap_objects_reclaimed
                    .saturating_add(reclaimed_heap);
            }
            Ok((reclaimed_tasks, reclaimed_heap))
        })
    }

    fn maybe_collect_runtime_at_safepoint(
        &mut self,
        current_frame: Option<&ExecutionFrame>,
        pending_heap_allocations: usize,
    ) -> Result<bool, RuntimeError> {
        let heap_collection_due = self
            .heap
            .live_len()
            .saturating_add(pending_heap_allocations)
            >= self.next_heap_collection_at;
        if !heap_collection_due && !self.tasks.collection_due() {
            return Ok(false);
        }
        self.collect_unreachable_runtime_at_safepoint(current_frame)?;
        let live = self.heap.live_len();
        self.next_heap_collection_at = live.saturating_mul(2).max(live.saturating_add(1024));
        Ok(true)
    }

    fn mark_runtime_graph(
        &mut self,
        current_frame: Option<&ExecutionFrame>,
        workspace: &mut RuntimeGraphMarkWorkspace,
        additional_roots: &[NativeCollectionRoot],
    ) -> Result<u32, RuntimeError> {
        workspace.clear();
        workspace.prepare_marks(self.tasks.slots.len(), self.heap.slot_len());
        #[cfg(feature = "solution-native-baseline")]
        let epoch = self
            .native_values
            .begin_marking()
            .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle))?;
        #[cfg(not(feature = "solution-native-baseline"))]
        let epoch = 0;

        #[cfg(feature = "solution-native-baseline")]
        {
            for root in additional_roots.iter().copied() {
                workspace.pending.push(RuntimeGraphWork::NativeValue(root));
            }
            for root in self.native_string_literal_handles.iter().flatten().copied() {
                workspace.pending.push(RuntimeGraphWork::NativeValue(root));
            }
        }
        #[cfg(not(feature = "solution-native-baseline"))]
        let _ = additional_roots;

        if let InitializationState::Failed(error) = &self.initialization
            && let Some(value) = error.thrown_value()
        {
            enqueue_runtime_root(RuntimeRoot::Value(value), &mut workspace.pending);
        }
        self.visit_runtime_roots(current_frame, &mut |root| {
            enqueue_runtime_root(root, &mut workspace.pending);
        })?;

        while let Some(work) = workspace.pending.pop() {
            match work {
                RuntimeGraphWork::Task(task) => {
                    let Some(record) = self
                        .tasks
                        .mark_for_collection(task, &mut workspace.marked_tasks)?
                    else {
                        continue;
                    };
                    self.visit_task_roots_record(record, &mut |root| {
                        enqueue_runtime_root(root, &mut workspace.pending);
                    })?;
                }
                RuntimeGraphWork::Heap(handle) => {
                    if !self
                        .heap
                        .mark_slot_for_collection(handle, &mut workspace.marked_heap)
                        .map_err(heap_error)?
                    {
                        continue;
                    }
                    let object = self.heap.get(handle).map_err(heap_error)?;
                    match object {
                        RuntimeHeapObject::Cell(value) => {
                            collect_runtime_references(value, &mut workspace.pending);
                        }
                        RuntimeHeapObject::Closure { captures, .. } => match captures {
                            RuntimeClosureCaptures::Interpreter(captures) => {
                                for capture in captures {
                                    collect_runtime_references(capture, &mut workspace.pending);
                                }
                            }
                            #[cfg(feature = "solution-native-baseline")]
                            RuntimeClosureCaptures::Native(captures) => {
                                for capture in captures.iter().copied() {
                                    match capture.tag {
                                        crate::native_abi::VJ_VALUE_HEAP_HANDLE
                                            if capture.is_nullable_heap_handle_sentinel() => {}
                                        crate::native_abi::VJ_VALUE_HEAP_HANDLE => {
                                            self.normalize_native_heap_handle(capture)?;
                                            workspace
                                                .pending
                                                .push(RuntimeGraphWork::NativeValue(capture));
                                        }
                                        crate::native_abi::VJ_VALUE_FUNCTION_ID => {
                                            if capture
                                                .as_native_closure_handle(
                                                    self.native_value_arena_id(),
                                                )
                                                .is_some()
                                            {
                                                workspace
                                                    .pending
                                                    .push(RuntimeGraphWork::NativeValue(capture));
                                            } else if capture.as_function_id().is_none() {
                                                return Err(RuntimeError::global(
                                                    RuntimeErrorKind::InvalidHeapHandle,
                                                ));
                                            }
                                        }
                                        crate::native_abi::VJ_VALUE_TASK_HANDLE => {
                                            workspace
                                                .pending
                                                .push(RuntimeGraphWork::NativeValue(capture));
                                        }
                                        crate::native_abi::VJ_VALUE_NULL
                                        | crate::native_abi::VJ_VALUE_BOOL
                                        | crate::native_abi::VJ_VALUE_INT
                                        | crate::native_abi::VJ_VALUE_FLOAT64
                                        | crate::native_abi::VJ_VALUE_HOST_FUNCTION_ID => {}
                                        _ => {
                                            return Err(RuntimeError::global(
                                                RuntimeErrorKind::InvalidHeapHandle,
                                            ));
                                        }
                                    }
                                }
                            }
                        },
                    }
                }
                #[cfg(feature = "solution-native-baseline")]
                RuntimeGraphWork::NativeValue(value) => {
                    if value.tag == crate::native_abi::VJ_VALUE_TASK_HANDLE {
                        workspace
                            .pending
                            .push(RuntimeGraphWork::Task(self.decode_native_task(value)?));
                        continue;
                    }
                    let slot = self
                        .native_values
                        .mark_root(epoch, value)
                        .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle))?;
                    if let Some(slot) = slot {
                        workspace.pending.push(RuntimeGraphWork::NativeSlot(slot));
                    }
                }
                #[cfg(feature = "solution-native-baseline")]
                RuntimeGraphWork::NativeSlot(slot) => {
                    self.native_values
                        .visit_marked_slot_edges(epoch, slot, |edge| match edge {
                            crate::native_values::NativeValueEdge::Runtime(value) => {
                                collect_runtime_references(value, &mut workspace.pending)
                            }
                            crate::native_values::NativeValueEdge::Native(value) => {
                                workspace.pending.push(RuntimeGraphWork::NativeValue(value))
                            }
                        })
                        .map_err(|_| RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle))?;
                }
            }
        }

        Ok(epoch)
    }

    fn visit_runtime_roots(
        &self,
        current_frame: Option<&ExecutionFrame>,
        visitor: &mut impl FnMut(RuntimeRoot<'_>),
    ) -> Result<(), RuntimeError> {
        for value in self.globals.values() {
            visitor(RuntimeRoot::Value(value));
        }
        for handle in self.external_closure_roots.keys().copied() {
            visitor(RuntimeRoot::Heap(handle));
        }
        if let Some(frame) = current_frame {
            visit_frame_roots(frame, visitor);
        }
        for caller in &self.active_callers {
            visit_frame_roots(&caller.frame, visitor);
        }
        for task in self.tasks.external_roots.keys().copied() {
            visitor(RuntimeRoot::Task(task));
        }
        for task in &self.ready {
            visitor(RuntimeRoot::Task(*task));
        }
        for task in self.tasks.ids() {
            if self.tasks.get(task).is_some_and(|record| {
                matches!(
                    record.state,
                    RuntimeTaskState::Pending
                        | RuntimeTaskState::Runnable
                        | RuntimeTaskState::Running
                        | RuntimeTaskState::Waiting
                )
            }) {
                visitor(RuntimeRoot::Task(task));
            }
        }
        #[cfg(feature = "solution-native-baseline")]
        for roots in &self.active_native_roots {
            for handle in roots {
                match handle.tag {
                    crate::native_abi::VJ_VALUE_HEAP_HANDLE
                        if handle.is_nullable_heap_handle_sentinel() => {}
                    crate::native_abi::VJ_VALUE_HEAP_HANDLE => {
                        visitor(RuntimeRoot::NativeValue(*handle));
                    }
                    crate::native_abi::VJ_VALUE_TASK_HANDLE => {
                        visitor(RuntimeRoot::Task(self.decode_native_task(*handle)?));
                    }
                    _ => {}
                }
            }
        }
        Ok(())
    }

    fn visit_task_roots(
        &self,
        task: TaskId,
        visitor: &mut impl FnMut(RuntimeRoot<'_>),
    ) -> Result<(), RuntimeError> {
        let Some(record) = self.tasks.get(task) else {
            return Ok(());
        };
        self.visit_task_roots_record(record, visitor)
    }

    fn visit_task_roots_record(
        &self,
        record: &RuntimeTask,
        visitor: &mut impl FnMut(RuntimeRoot<'_>),
    ) -> Result<(), RuntimeError> {
        for waiter in &record.waiters {
            visitor(RuntimeRoot::Task(*waiter));
        }
        if let Some(dependency) = record.waiting_on {
            visitor(RuntimeRoot::Task(dependency));
        }
        if let Some(continuation) = &record.continuation {
            match continuation {
                TaskContinuation::Interpreted(frame) => visit_frame_roots(frame, visitor),
                #[cfg(feature = "solution-native-baseline")]
                TaskContinuation::Native { activation, .. } => {
                    if let Some(value) = activation.resume_throw() {
                        visitor(RuntimeRoot::Value(value));
                    }
                    if !activation.is_root_safe() {
                        return Err(RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle));
                    }
                    for handle in activation.runtime_value_handles(self.native_value_arena_id()) {
                        visitor(RuntimeRoot::NativeValue(handle));
                    }
                    for mut handle in activation.runtime_task_handles() {
                        if handle.auxiliary == 0 {
                            handle.auxiliary = self.tasks.id;
                        }
                        visitor(RuntimeRoot::Task(self.decode_native_task(handle)?));
                    }
                }
            }
        }
        if let RuntimeTaskState::Fulfilled(value) = &record.state {
            visitor(RuntimeRoot::Value(value));
        }
        if let RuntimeTaskState::Failed(error) = &record.state
            && let Some(value) = error.thrown_value()
        {
            visitor(RuntimeRoot::Value(value));
        }
        #[cfg(feature = "solution-native-baseline")]
        if let RuntimeTaskState::FulfilledNative(value) = &record.state {
            visitor(RuntimeRoot::NativeValue(*value));
        }
        Ok(())
    }

    #[cfg(test)]
    pub(crate) fn runtime_heap_gc_stats(&self) -> (usize, usize) {
        (
            self.runtime_heap_collections,
            self.runtime_heap_objects_reclaimed,
        )
    }

    #[cfg(all(test, feature = "solution-native-baseline"))]
    pub(crate) fn native_value_collection_due(&self) -> bool {
        self.native_values.collection_due()
    }
}

impl<'program, 'host> Interpreter<'program, 'host> {
    #[cfg(test)]
    pub(crate) fn runtime_heap_gc_stats(&self) -> (usize, usize) {
        self.state.runtime_heap_gc_stats()
    }

    #[cfg(all(test, feature = "solution-native-baseline"))]
    pub(crate) fn native_value_collection_due(&self) -> bool {
        self.state.native_value_collection_due()
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn register_native_compilation_owner(
        &mut self,
        owner: crate::native_baseline::NativeCompilationOwner,
    ) {
        self.state.register_native_compilation_owner(owner);
    }

    #[cfg(all(test, feature = "solution-native-baseline"))]
    pub(crate) fn native_task_entry_count_for_test(&self) -> usize {
        self.state.native_task_entries.len().max(
            self.state
                .native_compilation_owners
                .iter()
                .map(crate::native_baseline::NativeCompilationOwner::task_entry_count)
                .sum(),
        )
    }

    #[cfg(all(
        test,
        feature = "solution-native-baseline",
        feature = "execution-diagnostics"
    ))]
    pub(crate) fn native_task_step_count_for_test(&self) -> u64 {
        self.state.diagnostics.native_task_steps
    }

    #[cfg(all(
        test,
        feature = "solution-native-baseline",
        feature = "execution-diagnostics"
    ))]
    pub(crate) fn native_task_suspension_count_for_test(&self) -> u64 {
        self.state.diagnostics.native_task_suspensions
    }

    #[cfg(all(test, feature = "solution-native-baseline"))]
    pub(crate) fn native_task_entries_have_live_owner_for_test(&self) -> bool {
        self.state.native_task_entries_have_live_owner_for_test()
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn set_native_type_facts(
        &mut self,
        arena: u64,
        tags: Vec<Option<u32>>,
        array_kinds: Vec<Option<crate::native_baseline::NativeArrayKinds>>,
    ) {
        self.state.set_native_type_facts(arena, tags, array_kinds);
    }

    pub fn new(
        program: &'program TypedCfgProgram,
        host: &'host mut dyn HostFunctions,
    ) -> Result<Self, RuntimeError> {
        host.link(&program.host_modules, program.types())
            .map_err(|error| RuntimeError::global(RuntimeErrorKind::HostLinkFailure(error)))?;
        Ok(Self {
            program,
            #[cfg(not(feature = "solution-native-baseline"))]
            state: ExecutionState::new(program)?,
            #[cfg(feature = "solution-native-baseline")]
            state: InterpreterState::Owned(Box::new(ExecutionState::new(program)?)),
            host,
            debugger: None,
            #[cfg(feature = "solution-tiered-jit")]
            tiered_profiles: HashMap::new(),
            #[cfg(feature = "solution-tiered-jit")]
            tiered_code: HashMap::new(),
            #[cfg(feature = "solution-tiered-jit")]
            tiered_rejected: HashSet::new(),
        })
    }

    /// Initialize source modules once in the checked dependency-first order,
    /// then invoke the requested function declaration.
    pub fn run_entry(
        &mut self,
        entry: DeclarationId,
        arguments: Vec<RuntimeValue>,
    ) -> Result<RuntimeValue, RuntimeError> {
        self.initialize_modules()?;
        self.invoke(entry, arguments)
    }

    /// Run an entry under an explicit cancellation scope. Initialization stays
    /// outside the scope; cancellation governs the requested invocation and
    /// async work it starts.
    pub fn run_entry_in_scope(
        &mut self,
        scope: &CancellationScope,
        entry: DeclarationId,
        arguments: Vec<RuntimeValue>,
    ) -> Result<RuntimeValue, RuntimeError> {
        self.initialize_modules()?;
        self.invoke_in_scope(scope, entry, arguments)
    }

    /// Create a root cancellation scope owned by this interpreter.
    pub fn create_cancellation_scope(&self) -> CancellationScope {
        CancellationScope {
            arena: self.state.tasks.id,
            state: Arc::new(CancellationState {
                request: None,
                cancelled: Arc::new(AtomicBool::new(false)),
                parent: None,
            }),
        }
    }

    /// Invoke a checked function under a scope. Async child tasks and host
    /// tasks created by that invocation inherit the scope.
    pub fn invoke_in_scope(
        &mut self,
        scope: &CancellationScope,
        declaration: DeclarationId,
        arguments: Vec<RuntimeValue>,
    ) -> Result<RuntimeValue, RuntimeError> {
        if scope.arena != self.state.tasks.id {
            return Err(RuntimeError::global(
                RuntimeErrorKind::ForeignCancellationScope,
            ));
        }
        let previous = self.state.active_cancellation_scope.replace(scope.clone());
        let result = self.invoke(declaration, arguments);
        self.state.active_cancellation_scope = previous;
        match result {
            Ok(value) if scope.is_cancelled() && !matches!(value, RuntimeValue::Task(_)) => {
                Err(RuntimeError::global(RuntimeErrorKind::Cancelled))
            }
            other => other,
        }
    }

    pub fn global(&self, declaration: DeclarationId) -> Option<&RuntimeValue> {
        self.state.globals.get(&declaration)
    }

    /// Create a host-owned task that can be passed into checked async VJ code.
    /// The handle is stable for the lifetime of this interpreter.
    pub fn create_pending_task(&mut self, result_type: TypeId) -> Result<TaskId, RuntimeError> {
        let state: &mut ExecutionState<'program> = &mut self.state;
        HostCallContext {
            program: Some(self.program),
            tasks: &mut state.tasks,
            types: self.program.types(),
            heap: &state.heap,
            closure_roots: &mut state.external_closure_roots,
            callbacks: &mut state.callbacks,
            callback_queues: None,
            created: Vec::new(),
            cancellation_scope: state.active_cancellation_scope.clone(),
            call_result_type: None,
        }
        .create_pending_task(result_type)
    }

    /// Settle a host-owned task once. Duplicate or late settlement is ignored
    /// and returns `Ok(false)`; a successful first settlement wakes waiters.
    pub fn settle_task(
        &mut self,
        task: TaskId,
        outcome: Result<RuntimeValue, RuntimeError>,
    ) -> Result<bool, RuntimeError> {
        let Some(record) = self.state.tasks.get(task) else {
            return Err(RuntimeError::global(RuntimeErrorKind::UnknownTask));
        };
        match &record.state {
            RuntimeTaskState::Pending => {}
            RuntimeTaskState::Fulfilled(_) | RuntimeTaskState::Failed(_) => return Ok(false),
            #[cfg(feature = "solution-native-baseline")]
            RuntimeTaskState::FulfilledNative(_) => return Ok(false),
            _ => {
                return Err(RuntimeError::global(
                    RuntimeErrorKind::TaskNotExternallySettleable,
                ));
            }
        }
        let cancellation_scope = self
            .state
            .tasks
            .get(task)
            .and_then(|record| record.cancellation_scope.clone());
        let outcome = if cancellation_scope
            .as_ref()
            .is_some_and(CancellationScope::is_cancelled)
        {
            Err(RuntimeError::global(RuntimeErrorKind::Cancelled))
        } else {
            outcome
        };
        if let Ok(value) = &outcome {
            let result_type = self.state.tasks.get(task).unwrap().result_type;
            if !self.value_matches_type(value, result_type) {
                return Err(RuntimeError::global(
                    RuntimeErrorKind::TaskResultTypeMismatch,
                ));
            }
        }
        self.state.settle_task(task, outcome);
        self.run_ready_tasks();
        Ok(true)
    }

    /// Wake tasks waiting inside cancelled scopes. Embedders should call this
    /// when their event loop observes a cancellation token or cancellation
    /// notification. The pump detaches each waiter from its dependency before
    /// scheduling it, so an unfinished host operation cannot keep the waiter
    /// alive forever.
    pub fn process_cancellations(&mut self) -> usize {
        let waiting = self
            .state
            .tasks
            .ids()
            .filter_map(|task| {
                let record = self.state.tasks.get(task)?;
                (matches!(record.state, RuntimeTaskState::Waiting)
                    && record
                        .cancellation_scope
                        .as_ref()
                        .is_some_and(CancellationScope::is_cancelled))
                .then_some((task, record.waiting_on))
            })
            .collect::<Vec<_>>();

        let mut scheduled = 0;
        for (task, dependency) in waiting {
            if let Some(dependency) = dependency
                && let Some(record) = self.state.tasks.get_mut(dependency)
            {
                record.waiters.retain(|waiter| *waiter != task);
            }
            let Some(record) = self.state.tasks.get_mut(task) else {
                continue;
            };
            if !matches!(record.state, RuntimeTaskState::Waiting) {
                continue;
            }
            record.waiting_on = None;
            record.state = RuntimeTaskState::Runnable;
            self.state.ready.push_back(task);
            scheduled += 1;
        }
        self.run_ready_tasks();
        scheduled
    }

    /// Read a settled task outcome. Pending and unknown handles return `None`.
    pub fn task_result(&self, task: TaskId) -> Option<Result<RuntimeValue, RuntimeError>> {
        self.state.settled_task_result(task)
    }

    /// Run the entry and, when it returns a task, keep the interpreter alive
    /// until that root task settles. Host I/O completions are applied only on
    /// this interpreter owner; host workers never enter VM state directly.
    pub fn run_entry_to_completion(
        &mut self,
        entry: DeclarationId,
        arguments: Vec<RuntimeValue>,
    ) -> Result<RuntimeValue, RuntimeError> {
        let root_scope = self.create_cancellation_scope();
        let result = self.run_entry_in_scope(&root_scope, entry, arguments)?;
        self.complete_root_result(root_scope, result)
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn run_native_entry(
        &mut self,
        entry_step: crate::native_abi::VjNativeStepFn,
        entry_result_tag: u32,
        entry_activation: crate::native_baseline::NativeActivation,
        entry: DeclarationId,
        complete_async_entry: bool,
    ) -> Result<RuntimeValue, RuntimeError> {
        self.initialize_modules()?;
        let root_scope = self.create_cancellation_scope();
        let previous = self
            .state
            .active_cancellation_scope
            .replace(root_scope.clone());
        let async_function = self
            .state
            .function(&entry)
            .filter(|function| function.asynchronous)
            .map(|function| {
                (
                    function_identity(function),
                    function
                        .result
                        .or_else(|| self.program.types().builtin(BuiltinType::Void)),
                )
            });
        if complete_async_entry && let Some((Some(identity), Some(result_type))) = async_function {
            let task = self.state.tasks.insert(RuntimeTask {
                function: Some(identity),
                result_type,
                continuation: Some(TaskContinuation::Native {
                    activation: entry_activation,
                    entry: Some(entry_step),
                }),
                state: RuntimeTaskState::Runnable,
                waiting_on: None,
                waiters: Vec::new(),
                cancellation_scope: Some(root_scope.clone()),
            });
            self.state.ready.push_back(task);
            self.state.active_cancellation_scope = previous;
            self.run_ready_tasks();
            return self.complete_root_result(root_scope, RuntimeValue::Task(task));
        }
        let result = crate::native_baseline::NativeBaselineBackend.execute_entry(
            self.program,
            &mut self.state,
            entry_step,
            entry_activation,
            entry_result_tag,
            entry,
            &mut *self.host,
            complete_async_entry,
        );
        self.state.active_cancellation_scope = previous;
        let mut result = result?;
        if complete_async_entry {
            let is_async = self
                .state
                .function(&entry)
                .is_some_and(|function| function.asynchronous);
            if is_async {
                let result_type = self
                    .state
                    .function(&entry)
                    .and_then(|function| function.result)
                    .or_else(|| self.program.types().builtin(BuiltinType::Void))
                    .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidControlFlow))?;
                result =
                    self.create_settled_native_async_entry_task(&root_scope, result_type, result)?;
            }
            self.complete_root_result(root_scope, result)
        } else {
            Ok(result)
        }
    }

    #[cfg(feature = "solution-native-baseline")]
    fn create_settled_native_async_entry_task(
        &mut self,
        scope: &CancellationScope,
        result_type: TypeId,
        value: RuntimeValue,
    ) -> Result<RuntimeValue, RuntimeError> {
        let previous = self.state.active_cancellation_scope.replace(scope.clone());
        let result = (|| {
            let task = self.create_pending_task(result_type)?;
            self.settle_task(task, Ok(value))?;
            Ok(RuntimeValue::Task(task))
        })();
        self.state.active_cancellation_scope = previous;
        result
    }

    fn complete_root_result(
        &mut self,
        root_scope: CancellationScope,
        result: RuntimeValue,
    ) -> Result<RuntimeValue, RuntimeError> {
        let RuntimeValue::Task(root_task) = result else {
            self.run_ready_tasks();
            return Ok(result);
        };

        let previous_settlements = self
            .state
            .callback_task_settlements
            .replace(VecDeque::new());
        let result = self.complete_root_task(root_scope, root_task);
        self.state.callback_task_settlements = previous_settlements;
        result
    }

    fn complete_root_task(
        &mut self,
        root_scope: CancellationScope,
        root_task: TaskId,
    ) -> Result<RuntimeValue, RuntimeError> {
        let mut callback_tasks = HashMap::<TaskId, (HostCallbackId, HostCallbackHandle)>::new();
        let mut callback_requests = HashSet::<HostCallbackId>::new();
        let mut active_callbacks = HashMap::<HostCallbackHandle, usize>::new();
        let mut pending_callback_releases = HashSet::<HostCallbackHandle>::new();
        loop {
            loop {
                let task = self
                    .state
                    .callback_task_settlements
                    .as_mut()
                    .expect("root task completion tracks callback task settlements")
                    .pop_front();
                let Some(task) = task else {
                    break;
                };
                let Some((request, callback)) = callback_tasks.remove(&task) else {
                    continue;
                };
                callback_requests.remove(&request);
                if let Some(active) = active_callbacks.get_mut(&callback) {
                    *active -= 1;
                    if *active == 0 {
                        active_callbacks.remove(&callback);
                    }
                }
                let Some(outcome) = self.task_result(task) else {
                    continue;
                };
                self.release_task(task)?;
                let outcome = outcome.map_err(|error| format!("{error:?}"));
                self.host
                    .complete_callback(request, outcome)
                    .map_err(|message| {
                        RuntimeError::global(RuntimeErrorKind::HostFailure(message))
                    })?;
                self.note_http_completion();
                if !active_callbacks.contains_key(&callback)
                    && pending_callback_releases.remove(&callback)
                {
                    self.release_completed_host_callback(callback)?;
                }
                // The host now owns a transport DTO, not a VJ RuntimeValue.
                // This callback boundary has no executing frame, and every
                // other in-flight callback remains rooted in callback_tasks.
                self.maybe_collect_runtime_at_safepoint(None, 0)?;
            }
            if let Some(outcome) = self.task_result(root_task) {
                return outcome;
            }
            match self
                .host
                .wait_for_event(Duration::from_millis(25))
                .map_err(|message| RuntimeError::global(RuntimeErrorKind::HostFailure(message)))?
            {
                HostEventPoll::Event(HostEvent::TaskCompletion(completion)) => {
                    let outcome = match completion.outcome {
                        Ok(value) => {
                            let result_type = self
                                .state
                                .tasks
                                .get(completion.task)
                                .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::UnknownTask))?
                                .result_type;
                            materialize_host_value(
                                self.program.types(),
                                &self.state.tasks,
                                &value,
                                result_type,
                            )
                            .ok_or_else(|| {
                                RuntimeError::global(RuntimeErrorKind::TaskResultTypeMismatch)
                            })
                        }
                        Err(message) => {
                            Err(RuntimeError::global(RuntimeErrorKind::HostFailure(message)))
                        }
                    };
                    self.settle_task(completion.task, outcome)?;
                }
                HostEventPoll::Event(HostEvent::Callback(invocation)) => {
                    self.note_http_callback();
                    if pending_callback_releases.contains(&invocation.callback) {
                        return Err(RuntimeError::global(RuntimeErrorKind::ClosureNotExternallyRooted));
                    }
                    if callback_requests.contains(&invocation.request) {
                        return Err(RuntimeError::global(RuntimeErrorKind::HostFailure(
                            "host reused an outstanding callback request ID".to_owned(),
                        )));
                    }
                    let scope = root_scope.child_with_request(Some(invocation.request));
                    let result = self.invoke_host_callback(
                        &scope,
                        invocation.callback,
                        invocation.arguments,
                    );
                    match result {
                        Ok(RuntimeValue::Task(task)) => {
                            self.retain_task(task)?;
                            callback_tasks.insert(task, (invocation.request, invocation.callback));
                            callback_requests.insert(invocation.request);
                            *active_callbacks.entry(invocation.callback).or_default() += 1;
                        }
                        Ok(value) => {
                            self.host
                                .complete_callback(invocation.request, Ok(value))
                                .map_err(|message| {
                                    RuntimeError::global(RuntimeErrorKind::HostFailure(message))
                                })?;
                            self.note_http_completion();
                        }
                        Err(error) => {
                            self.host
                                .complete_callback(invocation.request, Err(format!("{error:?}")))
                                .map_err(|message| {
                                    RuntimeError::global(RuntimeErrorKind::HostFailure(message))
                                })?;
                            self.note_http_completion();
                        }
                    }
                    self.run_ready_tasks();
                }
                HostEventPoll::Event(HostEvent::CallbackRelease(callback)) => {
                    if active_callbacks.contains_key(&callback) {
                        pending_callback_releases.insert(callback);
                    } else {
                        self.release_completed_host_callback(callback)?;
                    }
                }
                HostEventPoll::TimedOut => {
                    self.process_cancellations();
                }
                HostEventPoll::Unavailable => {
                    return Err(RuntimeError::global(RuntimeErrorKind::HostEventUnavailable));
                }
            }
        }
    }

    fn release_completed_host_callback(&mut self, callback: HostCallbackHandle) -> Result<(), RuntimeError> {
        let closure = self.state.callbacks.remove(&callback).ok_or_else(|| {
            RuntimeError::global(RuntimeErrorKind::ClosureNotExternallyRooted)
        })?;
        if matches!(closure, RuntimeValue::Closure(_)) {
            release_external_closure(&mut self.state.external_closure_roots, &closure)?;
        } else if !matches!(closure, RuntimeValue::Function(_)) {
            return Err(RuntimeError::global(RuntimeErrorKind::UnsupportedHostValue));
        }
        Ok(())
    }

    fn invoke_host_callback(
        &mut self,
        scope: &CancellationScope,
        callback: HostCallbackHandle,
        arguments: Vec<HostValue>,
    ) -> Result<RuntimeValue, RuntimeError> {
        let closure = self
            .state
            .callbacks
            .get(&callback)
            .cloned()
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::ClosureNotExternallyRooted))?;
        let (function, span, captures) = self.resolve_callback(&closure)?;
        if arguments.len() != function.parameters.len() {
            return Err(RuntimeError::at(
                function.module,
                span,
                RuntimeErrorKind::ArgumentCount,
            ));
        }
        let values = arguments
            .iter()
            .zip(&function.parameters)
            .map(|(value, parameter)| {
                materialize_host_value(self.program.types(), &self.state.tasks, value, parameter.ty)
                    .ok_or_else(|| {
                        RuntimeError::at(
                            function.module,
                            span,
                            RuntimeErrorKind::ArgumentTypeMismatch,
                        )
                    })
            })
            .collect::<Result<Vec<_>, _>>()?;
        self.invoke_resolved_callback(Some(scope), &closure, function, span, captures, values)
    }

    #[cfg(feature = "execution-diagnostics")]
    fn note_http_callback(&mut self) {
        self.state.diagnostics.http_callbacks += 1;
    }

    #[cfg(not(feature = "execution-diagnostics"))]
    fn note_http_callback(&mut self) {}

    #[cfg(feature = "execution-diagnostics")]
    fn note_http_completion(&mut self) {
        let counters = &mut self.state.diagnostics;
        counters.http_completions += 1;
        if counters.http_completions % 10_000 == 0 {
            let host_call_sites =
                self.program
                    .host_modules
                    .iter()
                    .flat_map(|module| {
                        module.spec.functions.iter().enumerate().filter_map(
                            |(ordinal, function)| {
                                let count = counters
                                    .host_call_sites
                                    .get(&(module.id.index(), ordinal))?;
                                Some(format!(
                                    "{}.{}={count}",
                                    module.spec.key.name, function.name
                                ))
                            },
                        )
                    })
                    .collect::<Vec<_>>()
                    .join(",");
            eprintln!(
                "[VJ_EXECUTION_DIAGNOSTICS] callbacks={} completions={} interpreted_cfg_instructions={} interpreted_cfg_terminators={} interpreted_cfg_calls={} task_advances={} interpreted_task_suspensions={} native_task_advances={} native_task_steps={} native_task_initial_steps={} native_task_resume_steps={} native_task_step_ns={} native_task_initial_step_ns={} native_task_resume_step_ns={} native_code_invoke_ns={} native_task_suspensions={} native_task_inline_resumes={} native_task_returns={} native_task_creates={} native_task_create_boundary_ns={} native_task_argument_decode_ns={} native_task_activation_setup_ns={} native_task_record_insert_ns={} native_task_initial_execution_ns={} native_task_safepoint_cleanup_ns={} native_task_result_encode_ns={} native_host_adapter_calls={} native_host_decode_ns={} native_host_encode_ns={} host_calls={} host_call_ns={} host_call_sites=[{}] host_call_site_ns=[{}] native_value_sweeps={} native_value_sweep_ns={}{}",
                counters.http_callbacks,
                counters.http_completions,
                counters.cfg_instructions,
                counters.cfg_terminators,
                counters.cfg_calls,
                counters.task_advances,
                counters.task_suspensions,
                counters.native_task_advances,
                counters.native_task_steps,
                counters.native_task_initial_steps,
                counters.native_task_resume_steps,
                counters.native_task_step_ns,
                counters.native_task_initial_step_ns,
                counters.native_task_resume_step_ns,
                counters.native_code_invoke_ns,
                counters.native_task_suspensions,
                counters.native_task_inline_resumes,
                counters.native_task_returns,
                counters.native_task_creates,
                counters.native_task_create_boundary_ns,
                counters.native_task_argument_decode_ns,
                counters.native_task_activation_setup_ns,
                counters.native_task_record_insert_ns,
                counters.native_task_initial_execution_ns,
                counters.native_task_safepoint_cleanup_ns,
                counters.native_task_result_encode_ns,
                counters.native_host_adapter_calls,
                counters.native_host_decode_ns,
                counters.native_host_encode_ns,
                counters.host_calls,
                counters.host_call_ns,
                host_call_sites,
                self.program
                    .host_modules
                    .iter()
                    .flat_map(|module| {
                        module.spec.functions.iter().enumerate().filter_map(
                            |(ordinal, function)| {
                                let ns = counters
                                    .host_call_site_ns
                                    .get(&(module.id.index(), ordinal))?;
                                Some(format!("{}.{}={ns}", module.spec.key.name, function.name))
                            },
                        )
                    })
                    .collect::<Vec<_>>()
                    .join(","),
                counters.native_value_sweeps,
                counters.native_value_sweep_ns,
                {
                    #[cfg(feature = "solution-tiered-jit")]
                    {
                        format!(
                            " tiered_eligible_calls={} tiered_compile_attempts={} tiered_compile_successes={} tiered_compile_rejections={} tiered_native_calls={}",
                            counters.tiered_eligible_calls,
                            counters.tiered_compile_attempts,
                            counters.tiered_compile_successes,
                            counters.tiered_compile_rejections,
                            counters.tiered_native_calls,
                        )
                    }
                    #[cfg(not(feature = "solution-tiered-jit"))]
                    {
                        String::new()
                    }
                },
            );
            let mut function_times = counters
                .native_task_function_times
                .iter()
                .map(|(function, timing)| {
                    let identity = match function {
                        CfgFunctionIdentity::Declaration(declaration) => format!(
                            "decl:{}:{}:{}",
                            declaration.module.index(),
                            declaration.item_index,
                            self.program
                                .diagnostic_function_name(*declaration)
                                .unwrap_or("unknown")
                        ),
                        CfgFunctionIdentity::Method(method) => format!(
                            "method:{}:{}:{}", method.module.index(), method.impl_item_index, method.method_index
                        ),
                        CfgFunctionIdentity::Closure(closure) => format!(
                            "closure:{}:{}:{}",
                            closure.module.index(),
                            closure.span.start,
                            closure.span.end
                        ),
                    };
                    let native_helpers = timing
                        .native_helpers
                        .iter()
                        .map(|(helper, detail)| {
                            format!("{}:{}:{}:{}", helper.replace(' ', "_"), detail.calls,
                                detail.sampled_calls, detail.sampled_elapsed_ns)
                        })
                        .collect::<Vec<_>>()
                        .join(",");
                    format!("{identity} steps={} elapsed_ns={} initial_steps={} initial_elapsed_ns={} resume_steps={} resume_elapsed_ns={} native_host_calls={} native_host_decode_ns={} native_host_encode_ns={} host_calls={} host_ns={} native_value_sweeps={} native_value_sweep_ns={} native_helpers=[{}]",
                        timing.steps, timing.elapsed_ns, timing.initial_steps, timing.initial_elapsed_ns,
                        timing.resume_steps, timing.resume_elapsed_ns, timing.native_host_calls,
                        timing.native_host_decode_ns, timing.native_host_encode_ns,
                        timing.host_calls, timing.host_ns, timing.native_value_sweeps,
                        timing.native_value_sweep_ns, native_helpers)
                })
                .collect::<Vec<_>>();
            function_times.sort();
            for timing in function_times {
                eprintln!("[VJ_NATIVE_TASK_FUNCTION_TIME] {timing}");
            }
            let identity_label = |function: CfgFunctionIdentity| match function {
                CfgFunctionIdentity::Declaration(declaration) => {
                    format!(
                        "decl:{}:{}",
                        declaration.module.index(),
                        declaration.item_index
                    )
                }
                CfgFunctionIdentity::Method(method) => format!(
                    "method:{}:{}:{}", method.module.index(), method.impl_item_index, method.method_index
                ),
                CfgFunctionIdentity::Closure(closure) => format!(
                    "closure:{}:{}:{}",
                    closure.module.index(),
                    closure.span.start,
                    closure.span.end
                ),
            };
            let mut async_call_edges = counters
                .native_async_call_edges
                .iter()
                .map(|((caller, callee), creates)| {
                    format!(
                        "caller={} callee={} creates={creates}",
                        identity_label(*caller),
                        identity_label(*callee)
                    )
                })
                .collect::<Vec<_>>();
            async_call_edges.sort();
            for edge in async_call_edges {
                eprintln!("[VJ_NATIVE_ASYNC_CALL_EDGE] {edge}");
            }
        }
    }

    #[cfg(not(feature = "execution-diagnostics"))]
    fn note_http_completion(&mut self) {}

    /// Register that the embedder retains a task handle outside VJ-managed
    /// values. Pair each successful call with exactly one `release_task`.
    pub fn retain_task(&mut self, task: TaskId) -> Result<(), RuntimeError> {
        self.state.tasks.retain_external(task)
    }

    /// Drop one embedder-owned task root. Releasing an unregistered handle is
    /// an error so root accounting mistakes do not silently accumulate.
    pub fn release_task(&mut self, task: TaskId) -> Result<(), RuntimeError> {
        self.state.tasks.release_external(task)
    }

    /// Keep a closure environment alive while the embedder retains its value.
    /// Pair each successful call with one `release_closure` call.
    pub fn retain_closure(&mut self, closure: &RuntimeValue) -> Result<(), RuntimeError> {
        let state: &mut ExecutionState<'program> = &mut self.state;
        retain_external_closure(&state.heap, &mut state.external_closure_roots, closure)
    }

    /// Release one embedder-owned closure root previously registered with
    /// `retain_closure`. Unbalanced releases are reported.
    pub fn release_closure(&mut self, closure: &RuntimeValue) -> Result<(), RuntimeError> {
        release_external_closure(&mut self.state.external_closure_roots, closure)
    }

    /// Invoke a retained closure on the interpreter owner thread. Arguments
    /// are checked at this host boundary before the function body runs.
    pub fn invoke_closure_value(
        &mut self,
        closure: &RuntimeValue,
        arguments: Vec<RuntimeValue>,
    ) -> Result<RuntimeValue, RuntimeError> {
        self.invoke_closure_value_with_scope(None, closure, arguments)
    }

    /// Invoke a retained callback under the host service's cancellation
    /// scope, so async work created by the callback inherits service shutdown.
    pub fn invoke_closure_value_in_scope(
        &mut self,
        scope: &CancellationScope,
        closure: &RuntimeValue,
        arguments: Vec<RuntimeValue>,
    ) -> Result<RuntimeValue, RuntimeError> {
        self.invoke_closure_value_with_scope(Some(scope), closure, arguments)
    }

    fn invoke_closure_value_with_scope(
        &mut self,
        scope: Option<&CancellationScope>,
        closure: &RuntimeValue,
        arguments: Vec<RuntimeValue>,
    ) -> Result<RuntimeValue, RuntimeError> {
        if scope.is_some_and(|scope| scope.arena != self.state.tasks.id) {
            return Err(RuntimeError::global(
                RuntimeErrorKind::ForeignCancellationScope,
            ));
        }
        let (function, span, captures) = self.resolve_callback(closure)?;
        self.invoke_resolved_callback(scope, closure, function, span, captures, arguments)
    }

    fn resolve_callback(
        &mut self,
        closure: &RuntimeValue,
    ) -> Result<(&'program TypedCfgFunction, Span, Vec<RuntimeValue>), RuntimeError> {
        let target = match closure {
            RuntimeValue::Closure(handle) => {
                let (module, span) = match self.state.heap.get(*handle).map_err(heap_error)? {
                    RuntimeHeapObject::Closure { code, .. } => (code.module, code.span),
                    RuntimeHeapObject::Cell(_) => {
                        return Err(RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle));
                    }
                };
                let (function, captures) = self.closure_target(*handle, module, span)?;
                (function, span, captures)
            }
            RuntimeValue::Function(declaration) => {
                let function = self
                    .state
                    .function(declaration)
                    .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::MissingFunction))?;
                let span = function
                    .blocks
                    .iter()
                    .flat_map(|block| &block.instructions)
                    .map(|instruction| instruction.source)
                    .next()
                    .unwrap_or(Span { start: 0, end: 0 });
                (function, span, Vec::new())
            }
            _ => return Err(RuntimeError::global(RuntimeErrorKind::UnsupportedHostValue)),
        };
        Ok(target)
    }

    fn invoke_resolved_callback(
        &mut self,
        scope: Option<&CancellationScope>,
        closure: &RuntimeValue,
        function: &'program TypedCfgFunction,
        span: Span,
        captures: Vec<RuntimeValue>,
        arguments: Vec<RuntimeValue>,
    ) -> Result<RuntimeValue, RuntimeError> {
        if arguments.len() != function.parameters.len() {
            return Err(RuntimeError::at(
                function.module,
                span,
                RuntimeErrorKind::ArgumentCount,
            ));
        }
        if arguments
            .iter()
            .zip(&function.parameters)
            .any(|(argument, parameter)| !self.value_matches_type(argument, parameter.ty))
        {
            return Err(RuntimeError::at(
                function.module,
                span,
                RuntimeErrorKind::ArgumentTypeMismatch,
            ));
        }
        let previous_scope =
            scope.and_then(|scope| self.state.active_cancellation_scope.replace(scope.clone()));
        let result = {
            #[cfg(feature = "solution-native-baseline")]
            let native_declaration = function.declaration.or_else(|| {
                function
                    .closure_code
                    .and_then(crate::native_baseline::synthetic_closure_declaration)
            });
            #[cfg(feature = "solution-native-baseline")]
            if !self.state.native_compilation_owners.is_empty()
                && let Some(declaration) = native_declaration
            {
                // Keep callbacks on the checked interpreter path while the
                // component baseline compiles. Only the fully published
                // catalog may supply native dispatch entries.
                let invocations = self.state.record_native_invocation(declaration);
                if invocations > crate::native_baseline::NATIVE_BASELINE_PROMOTION_THRESHOLD {
                    for owner in &self.state.native_compilation_owners {
                        if let Err(error) = owner.schedule_component_baseline() {
                            eprintln!("[VJ_NATIVE_BASELINE_COMPILE_FAILED] {error}");
                        }
                    }
                    let _ = self.state.ready_or_schedule_native_task(declaration);
                }
            }
            #[cfg(feature = "solution-native-baseline")]
            if let Some(declaration) = native_declaration
                && let Some(entry) = self.state.native_task_entry(&declaration)
            {
                let mut native_arguments = Vec::with_capacity(arguments.len() + captures.len());
                for (value, parameter) in arguments.iter().zip(&function.parameters) {
                    native_arguments.push(crate::native_baseline::encode_native_resume_value(
                        &mut self.state,
                        value.clone(),
                        parameter.ty,
                        self.program,
                        "native-task-argument",
                    )?);
                }
                for (value, capture) in captures.iter().zip(&function.captures) {
                    native_arguments.push(crate::native_baseline::encode_native_resume_value(
                        &mut self.state,
                        value.clone(),
                        capture.ty,
                        self.program,
                        "native-task-capture",
                    )?);
                }
                for value in &mut native_arguments {
                    if value.tag == crate::native_abi::VJ_VALUE_HEAP_HANDLE {
                        value.auxiliary = 0;
                    }
                }
                let mut activation = crate::native_baseline::NativeActivation::for_native_task(
                    entry.continuation_slot_count,
                    native_arguments,
                    entry.cancellation_resume_states.clone(),
                    entry.continuation_slot_tags.clone(),
                );
                if function.asynchronous {
                    self.state
                        .create_native_task(
                            function,
                            function.parameters.len(),
                            function.captures.len(),
                            activation,
                            entry.step,
                            false,
                            false,
                        )
                        .map(|task| {
                            self.advance_task(task);
                            RuntimeValue::Task(task)
                        })
                } else if entry.allows_sync_call {
                    // A host callback can be synchronous in the VJ type
                    // system while still creating nested async activations.
                    // Run it through the task owner so those activations use
                    // the same continuation machinery as ordinary entry calls.
                    let task = self.state.create_native_task(
                        function,
                        function.parameters.len(),
                        function.captures.len(),
                        activation,
                        entry.step,
                        true,
                        false,
                    )?;
                    self.advance_task(task);
                    self.state.settled_task_result(task).unwrap_or_else(|| {
                        Err(RuntimeError::at(
                            function.module,
                            span,
                            RuntimeErrorKind::InvalidControlFlow,
                        ))
                    })
                } else {
                    let result_type = function.result.ok_or_else(|| {
                        RuntimeError::global(RuntimeErrorKind::InvalidControlFlow)
                    })?;
                    match crate::native_baseline::NativeBaselineBackend::execute_task_step(
                        self.program,
                        &mut self.state,
                        &mut *self.host,
                        entry.step,
                        &mut activation,
                        result_type,
                        true,
                    )? {
                        crate::native_baseline::NativeStepOutcome::Returned { value, .. } => value
                            .ok_or_else(|| {
                                RuntimeError::global(RuntimeErrorKind::InvalidControlFlow)
                            }),
                        crate::native_baseline::NativeStepOutcome::Activation(_) => {
                            Err(RuntimeError::at(
                                function.module,
                                span,
                                RuntimeErrorKind::InvalidControlFlow,
                            ))
                        }
                        crate::native_baseline::NativeStepOutcome::CallActivation(_) => {
                            Err(RuntimeError::at(
                                function.module,
                                span,
                                RuntimeErrorKind::InvalidControlFlow,
                            ))
                        }
                        crate::native_baseline::NativeStepOutcome::Pending { .. } => {
                            Err(RuntimeError::at(
                                function.module,
                                span,
                                RuntimeErrorKind::InvalidControlFlow,
                            ))
                        }
                    }
                }
            } else {
                self.call_resolved_callback(closure, function, span, arguments, captures)
            }
            #[cfg(not(feature = "solution-native-baseline"))]
            {
                self.call_resolved_callback(closure, function, span, arguments, captures)
            }
        };
        if scope.is_some() {
            self.state.active_cancellation_scope = previous_scope;
        }
        match result {
            Ok(value)
                if scope.is_some_and(CancellationScope::is_cancelled)
                    && !matches!(value, RuntimeValue::Task(_)) =>
            {
                Err(RuntimeError::global(RuntimeErrorKind::Cancelled))
            }
            other => other,
        }
    }

    /// Reclaim unreachable terminal tasks and managed heap objects. Call only
    /// at an execution safepoint. Register task and closure handles retained
    /// outside VJ values; each retention must be balanced by its release.
    /// Pending and runnable tasks remain roots because they may still settle
    /// or execute; stale handles are rejected by their generation number.
    pub fn collect_unreachable_tasks(&mut self) -> Result<usize, RuntimeError> {
        self.state
            .collect_unreachable_runtime_at_safepoint(None)
            .map(|(reclaimed_tasks, _)| reclaimed_tasks)
    }

    fn collect_unreachable_tasks_with_current_frame(
        &mut self,
        current_frame: Option<&ExecutionFrame>,
    ) -> Result<usize, RuntimeError> {
        self.state
            .collect_unreachable_runtime_at_safepoint(current_frame)
            .map(|(reclaimed_tasks, _)| reclaimed_tasks)
    }

    /// Collect both runtime heap objects and terminal tasks using one graph
    /// traversal, so heap-held tasks and task-held closures remain reachable.
    pub fn collect_unreachable_runtime(&mut self) -> Result<(usize, usize), RuntimeError> {
        self.state.collect_unreachable_runtime_at_safepoint(None)
    }

    fn maybe_collect_runtime_at_safepoint(
        &mut self,
        current_frame: Option<&ExecutionFrame>,
        pending_heap_allocations: usize,
    ) -> Result<bool, RuntimeError> {
        self.state
            .maybe_collect_runtime_at_safepoint(current_frame, pending_heap_allocations)
    }

    fn closure_target(
        &mut self,
        handle: HeapId,
        module: ModuleId,
        span: Span,
    ) -> Result<(&'program TypedCfgFunction, Vec<RuntimeValue>), RuntimeError> {
        self.closure_parts(handle, module, span)
    }

    fn closure_parts(
        &mut self,
        handle: HeapId,
        module: ModuleId,
        span: Span,
    ) -> Result<(&'program TypedCfgFunction, Vec<RuntimeValue>), RuntimeError> {
        let (code, captures) = match self.state.heap.get(handle).map_err(heap_error)? {
            RuntimeHeapObject::Closure { code, captures } => (*code, captures.clone()),
            RuntimeHeapObject::Cell(_) => {
                return Err(RuntimeError::at(
                    module,
                    span,
                    RuntimeErrorKind::InvalidHeapHandle,
                ));
            }
        };
        let function = self
            .state
            .closure_function(&code)
            .ok_or_else(|| RuntimeError::at(module, span, RuntimeErrorKind::MissingFunction))?;
        let capture_count = match &captures {
            RuntimeClosureCaptures::Interpreter(values) => values.len(),
            #[cfg(feature = "solution-native-baseline")]
            RuntimeClosureCaptures::Native(values) => values.len(),
        };
        if capture_count != function.captures.len() {
            return Err(RuntimeError::at(
                module,
                span,
                RuntimeErrorKind::InvalidControlFlow,
            ));
        }
        let captures = match captures {
            RuntimeClosureCaptures::Interpreter(captures) => captures,
            #[cfg(feature = "solution-native-baseline")]
            RuntimeClosureCaptures::Native(captures) => captures
                .iter()
                .copied()
                .zip(&function.captures)
                .map(|(value, capture)| match capture.mode {
                    CaptureMode::Value => crate::native_baseline::decode_native_typed_value(
                        value,
                        capture.ty,
                        &self.state,
                        self.program,
                    ),
                    CaptureMode::SharedCell => {
                        self.state
                            .native_cell_reference(value, capture.ty, self.program.types())
                    }
                })
                .collect::<Result<Vec<_>, _>>()
                .map_err(|error| RuntimeError::at(module, span, error.kind))?,
        };
        Ok((function, captures))
    }

    fn make_closure(
        &mut self,
        code: ClosureCodeId,
        captures: &[CfgCapture],
        locals: &mut DenseLocalSlots,
        module: ModuleId,
        span: Span,
    ) -> Result<RuntimeValue, RuntimeError> {
        let function = self
            .state
            .closure_function(&code)
            .ok_or_else(|| RuntimeError::at(module, span, RuntimeErrorKind::MissingFunction))?;
        if function.closure_code != Some(code)
            || function.captures.len() != captures.len()
            || function
                .captures
                .iter()
                .zip(captures)
                .any(|(expected, actual)| expected.mode != actual.mode || expected.ty != actual.ty)
        {
            return Err(RuntimeError::at(
                module,
                span,
                RuntimeErrorKind::InvalidControlFlow,
            ));
        }
        let mut environment = Vec::with_capacity(captures.len());
        for capture in captures {
            let current = locals
                .get(capture.slot)
                .cloned()
                .ok_or_else(|| RuntimeError::at(module, span, RuntimeErrorKind::MissingLocal))?;
            match capture.mode {
                CaptureMode::Value => {
                    if let RuntimeValue::Cell(handle) = current {
                        let RuntimeHeapObject::Cell(value) =
                            self.state.heap.get(handle).map_err(heap_error)?
                        else {
                            return Err(RuntimeError::at(
                                module,
                                span,
                                RuntimeErrorKind::InvalidHeapHandle,
                            ));
                        };
                        environment.push(value.clone());
                    } else {
                        environment.push(current);
                    }
                }
                CaptureMode::SharedCell => match current {
                    RuntimeValue::Cell(handle) => environment.push(RuntimeValue::Cell(handle)),
                    value => {
                        let handle = self
                            .state
                            .heap
                            .allocate(RuntimeHeapObject::Cell(value))
                            .map_err(heap_error)?;
                        if !locals.set(capture.slot, RuntimeValue::Cell(handle)) {
                            return Err(RuntimeError::at(
                                module,
                                span,
                                RuntimeErrorKind::InvalidControlFlow,
                            ));
                        }
                        environment.push(RuntimeValue::Cell(handle));
                    }
                },
            }
        }
        self.state
            .allocate_closure(self.program.types(), code, environment, module, span)
    }

    fn append_array_binding(
        &mut self,
        function: &TypedCfgFunction,
        locals: &mut DenseLocalSlots,
        slot: LocalSlotId,
        value: RuntimeValue,
        span: Span,
    ) -> Result<(), RuntimeError> {
        let fail = |kind| RuntimeError::at(function.module, span, kind);
        let local = function
            .locals
            .iter()
            .find(|local| local.slot == slot)
            .ok_or_else(|| fail(RuntimeErrorKind::MissingLocal))?;
        let element_type = match self.program.types().get(local.ty) {
            Ok(TypeKind::Array(element)) => *element,
            _ => return Err(fail(RuntimeErrorKind::InvalidControlFlow)),
        };
        if !runtime_value_matches_type(
            self.program.types(),
            &self.state.tasks,
            &value,
            element_type,
        ) {
            return Err(fail(RuntimeErrorKind::InvalidOperand));
        }
        let target = locals
            .get_mut(slot)
            .ok_or_else(|| fail(RuntimeErrorKind::MissingLocal))?;
        match target {
            RuntimeValue::Array(values) => Arc::make_mut(values).push(value),
            RuntimeValue::Cell(handle) => {
                let RuntimeHeapObject::Cell(cell) =
                    self.state.heap.get_mut(*handle).map_err(heap_error)?
                else {
                    return Err(fail(RuntimeErrorKind::InvalidHeapHandle));
                };
                let RuntimeValue::Array(values) = cell else {
                    return Err(fail(RuntimeErrorKind::InvalidControlFlow));
                };
                Arc::make_mut(values).push(value);
            }
            _ => return Err(fail(RuntimeErrorKind::InvalidControlFlow)),
        }
        Ok(())
    }

    fn set_array_element_binding(
        &mut self,
        function: &TypedCfgFunction,
        locals: &mut DenseLocalSlots,
        slot: LocalSlotId,
        index: RuntimeValue,
        value: RuntimeValue,
        span: Span,
    ) -> Result<RuntimeValue, RuntimeError> {
        let fail = |kind| RuntimeError::at(function.module, span, kind);
        let RuntimeValue::Integer(index) = index else {
            return Err(fail(RuntimeErrorKind::InvalidOperand));
        };
        let index = usize::try_from(index).map_err(|_| fail(RuntimeErrorKind::InvalidIndex))?;
        let local = function
            .locals
            .iter()
            .find(|local| local.slot == slot)
            .ok_or_else(|| fail(RuntimeErrorKind::MissingLocal))?;
        let element_type = match self.program.types().get(local.ty) {
            Ok(TypeKind::Array(element)) => *element,
            _ => return Err(fail(RuntimeErrorKind::InvalidControlFlow)),
        };
        if !runtime_value_matches_type(
            self.program.types(),
            &self.state.tasks,
            &value,
            element_type,
        ) {
            return Err(fail(RuntimeErrorKind::InvalidOperand));
        }
        let result = value.clone();
        let target = locals
            .get_mut(slot)
            .ok_or_else(|| fail(RuntimeErrorKind::MissingLocal))?;
        match target {
            RuntimeValue::Array(values) => {
                if index >= values.len() {
                    return Err(fail(RuntimeErrorKind::InvalidIndex));
                }
                Arc::make_mut(values)[index] = value;
            }
            RuntimeValue::Cell(handle) => {
                let RuntimeHeapObject::Cell(cell) =
                    self.state.heap.get_mut(*handle).map_err(heap_error)?
                else {
                    return Err(fail(RuntimeErrorKind::InvalidHeapHandle));
                };
                let RuntimeValue::Array(values) = cell else {
                    return Err(fail(RuntimeErrorKind::InvalidControlFlow));
                };
                if index >= values.len() {
                    return Err(fail(RuntimeErrorKind::InvalidIndex));
                }
                Arc::make_mut(values)[index] = value;
            }
            _ => return Err(fail(RuntimeErrorKind::InvalidControlFlow)),
        }
        Ok(result)
    }

    fn set_struct_field_binding(
        &mut self,
        function: &TypedCfgFunction,
        locals: &mut DenseLocalSlots,
        slot: LocalSlotId,
        name: &str,
        field_index: usize,
        value: RuntimeValue,
        field_type: TypeId,
        span: Span,
    ) -> Result<RuntimeValue, RuntimeError> {
        let fail = |kind| RuntimeError::at(function.module, span, kind);
        let local = function
            .locals
            .iter()
            .find(|local| local.slot == slot)
            .ok_or_else(|| fail(RuntimeErrorKind::MissingLocal))?;
        if !matches!(
            self.program.types().get(local.ty),
            Ok(TypeKind::Nominal { .. })
        ) || !runtime_value_matches_type(
            self.program.types(),
            &self.state.tasks,
            &value,
            field_type,
        ) {
            return Err(fail(RuntimeErrorKind::InvalidStructValue));
        }
        let result = value.clone();
        let target = locals
            .get_mut(slot)
            .ok_or_else(|| fail(RuntimeErrorKind::MissingLocal))?;
        let set_field =
            |target: &mut RuntimeValue, value: RuntimeValue| -> Result<(), RuntimeErrorKind> {
                let (declaration, type_arguments, mut fields) = match target {
                    RuntimeValue::Struct {
                        declaration,
                        type_arguments,
                        fields,
                    } => (*declaration, Arc::clone(type_arguments), fields.to_vec()),
                    _ => return Err(RuntimeErrorKind::InvalidStructValue),
                };
                let Some((field_name, field)) = fields.get_mut(field_index) else {
                    return Err(RuntimeErrorKind::MissingStructField);
                };
                if field_name != name {
                    return Err(RuntimeErrorKind::InvalidStructValue);
                }
                *field = value;
                *target = RuntimeValue::Struct {
                    declaration,
                    type_arguments,
                    fields: Arc::from(fields),
                };
                Ok(())
            };
        match target {
            RuntimeValue::Cell(handle) => {
                let RuntimeHeapObject::Cell(cell) =
                    self.state.heap.get_mut(*handle).map_err(heap_error)?
                else {
                    return Err(fail(RuntimeErrorKind::InvalidHeapHandle));
                };
                set_field(cell, value).map_err(fail)?;
            }
            _ => set_field(target, value).map_err(fail)?,
        }
        Ok(result)
    }

    fn load_local(
        &self,
        locals: &DenseLocalSlots,
        slot: LocalSlotId,
        module: ModuleId,
        span: Span,
    ) -> Result<RuntimeValue, RuntimeError> {
        let value = locals
            .get(slot)
            .ok_or_else(|| RuntimeError::at(module, span, RuntimeErrorKind::MissingLocal))?;
        match value {
            RuntimeValue::Cell(handle) => match self.state.heap.get(*handle).map_err(heap_error)? {
                RuntimeHeapObject::Cell(value) => Ok(value.clone()),
                RuntimeHeapObject::Closure { .. } => Err(RuntimeError::at(
                    module,
                    span,
                    RuntimeErrorKind::InvalidHeapHandle,
                )),
            },
            value => Ok(value.clone()),
        }
    }

    fn store_local(
        &mut self,
        locals: &mut DenseLocalSlots,
        slot: LocalSlotId,
        value: RuntimeValue,
        module: ModuleId,
        span: Span,
    ) -> Result<(), RuntimeError> {
        match locals.get(slot) {
            Some(RuntimeValue::Cell(handle)) => {
                let object = self.state.heap.get_mut(*handle).map_err(heap_error)?;
                match object {
                    RuntimeHeapObject::Cell(contents) => *contents = value,
                    RuntimeHeapObject::Closure { .. } => {
                        return Err(RuntimeError::at(
                            module,
                            span,
                            RuntimeErrorKind::InvalidHeapHandle,
                        ));
                    }
                }
            }
            _ => {
                if !locals.set(slot, value) {
                    return Err(RuntimeError::at(
                        module,
                        span,
                        RuntimeErrorKind::InvalidControlFlow,
                    ));
                }
            }
        }
        Ok(())
    }

    /// Enumerate direct runtime roots without copying values or frames. During
    /// execution, callers provide the current dispatcher frame; parked callers
    /// and all other interpreter-owned roots are discovered here.
    fn visit_runtime_roots(
        &self,
        current_frame: Option<&ExecutionFrame>,
        visitor: &mut impl FnMut(RuntimeRoot<'_>),
    ) -> Result<(), RuntimeError> {
        self.state.visit_runtime_roots(current_frame, visitor)
    }

    /// Enumerate the task graph edges and values owned by one reachable task.
    fn visit_task_roots(
        &self,
        task: TaskId,
        visitor: &mut impl FnMut(RuntimeRoot<'_>),
    ) -> Result<(), RuntimeError> {
        self.state.visit_task_roots(task, visitor)
    }

    fn run_ready_tasks(&mut self) {
        if !self.state.begin_scheduler() {
            return;
        }
        loop {
            let queues = &mut self.state.callback_queues;
            if let Some(work) = queues.external.pop_front().or_else(|| queues.next_tick.pop_front()) {
                self.run_scheduled_callback(work);
            } else if let Some(task) = self.state.next_ready_task() {
                self.advance_task(task);
            } else {
                break;
            }
        }
        self.state.finish_scheduler();
    }

    fn run_scheduled_callback(&mut self, work: ScheduledCallback) {
        let outcome = if work.scope.as_ref().is_some_and(CancellationScope::is_cancelled) {
            Err(RuntimeError::global(RuntimeErrorKind::Cancelled))
        } else {
            let callback = self.state.callbacks.get(&work.handle).cloned();
            match callback {
                Some(callback) => self.invoke_closure_value_with_scope(work.scope.as_ref(), &callback, Vec::new()),
                None => Err(RuntimeError::global(RuntimeErrorKind::ClosureNotExternallyRooted)),
            }
        };
        let released = self.release_completed_host_callback(work.handle);
        let outcome = outcome.and(released.map(|()| RuntimeValue::Null));
        if let Some(task) = work.completion {
            if let Err(error) = self.settle_task(task, outcome) {
                eprintln!("VJ event-loop callback settlement failed: {error:?}");
            }
        } else if let Err(error) = outcome {
            if !matches!(error.kind, RuntimeErrorKind::Cancelled) {
                eprintln!("VJ event-loop callback failed: {error:?}");
            }
        }
    }

    fn advance_task(&mut self, task: TaskId) {
        #[cfg(feature = "execution-diagnostics")]
        {
            self.state.diagnostics.task_advances += 1;
        }
        let scope = self
            .state
            .tasks
            .get(task)
            .and_then(|record| record.cancellation_scope.clone());
        let previous = std::mem::replace(&mut self.state.active_cancellation_scope, scope.clone());
        // A cancelled task still owns its parked continuation. Let the
        // execution owner route that continuation through its checked cleanup
        // edge before the task is settled as Cancelled.
        self.advance_task_inner(task);
        self.state.active_cancellation_scope = previous;
    }

    fn advance_task_inner(&mut self, task: TaskId) {
        loop {
            let Some(record) = self.state.tasks.get_mut(task) else {
                return;
            };
            if !matches!(&record.state, RuntimeTaskState::Runnable) {
                return;
            }
            let (Some(function_id), Some(continuation)) =
                (record.function, record.continuation.take())
            else {
                self.state.settle_task(
                    task,
                    Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow)),
                );
                return;
            };
            let mut frame = match continuation {
                TaskContinuation::Interpreted(frame) => frame,
                #[cfg(feature = "solution-native-baseline")]
                TaskContinuation::Native { activation, entry } => {
                    record.state = RuntimeTaskState::Running;
                    if let Some(entry) = entry {
                        self.advance_native_task(task, function_id, activation, entry);
                    } else {
                        self.state.settle_task(
                            task,
                            Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow)),
                        );
                    }
                    return;
                }
            };
            record.state = RuntimeTaskState::Running;
            let function = self.state.function_by_identity(function_id);
            let Some(function) = function else {
                self.state.settle_task(
                    task,
                    Err(RuntimeError::global(RuntimeErrorKind::MissingFunction)),
                );
                return;
            };
            let outcome = self.run_frame_until_suspend(function, &mut frame, Some(task));
            match outcome {
                Err(error) => {
                    self.state.settle_task(task, Err(error));
                    return;
                }
                Ok(FrameOutcome::Returned(value)) => {
                    if self.cancellation_is_requested() {
                        self.state.settle_task(
                            task,
                            Err(RuntimeError::global(RuntimeErrorKind::Cancelled)),
                        );
                        return;
                    }
                    if self
                        .value_matches_type(&value, self.state.tasks.get(task).unwrap().result_type)
                    {
                        self.state.settle_task(task, Ok(value));
                    } else {
                        self.state.settle_task(
                            task,
                            Err(RuntimeError::at(
                                function.module,
                                UNKNOWN_SPAN,
                                RuntimeErrorKind::TaskResultTypeMismatch,
                            )),
                        );
                    }
                    return;
                }
                Ok(FrameOutcome::StartAsyncCall { .. }) => {
                    self.state.settle_task(
                        task,
                        Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow)),
                    );
                    return;
                }
                Ok(FrameOutcome::Suspended {
                    function: suspending_function,
                    task: awaited,
                    result_type,
                    block,
                }) => {
                    #[cfg(feature = "execution-diagnostics")]
                    {
                        self.state.diagnostics.task_suspensions += 1;
                    }
                    let Some(suspending_identity) = function_identity(suspending_function) else {
                        self.state.settle_task(
                            task,
                            Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow)),
                        );
                        return;
                    };
                    let Some(liveness) = self
                        .state
                        .suspension_liveness
                        .get(&(suspending_identity, block))
                    else {
                        self.state.settle_task(
                            task,
                            Err(RuntimeError::at(
                                suspending_function.module,
                                UNKNOWN_SPAN,
                                RuntimeErrorKind::InvalidControlFlow,
                            )),
                        );
                        return;
                    };
                    frame.retain_suspension_slots(liveness);
                    if let Some(record) = self.state.tasks.get_mut(task) {
                        record.function = Some(suspending_identity);
                    }
                    let RuntimeValue::Task(dependency) = awaited else {
                        self.state.settle_task(
                            task,
                            Err(RuntimeError::at(
                                suspending_function.module,
                                UNKNOWN_SPAN,
                                RuntimeErrorKind::ExpectedTask,
                            )),
                        );
                        return;
                    };
                    if self.would_create_wait_cycle(task, dependency) {
                        self.state.settle_task(
                            task,
                            Err(RuntimeError::at(
                                suspending_function.module,
                                UNKNOWN_SPAN,
                                RuntimeErrorKind::CyclicAwait,
                            )),
                        );
                        return;
                    }
                    let dependency_state = match self.state.tasks.get(dependency) {
                        Some(record) if record.result_type == result_type => record.state.clone(),
                        Some(_) => {
                            self.state.settle_task(
                                task,
                                Err(RuntimeError::at(
                                    suspending_function.module,
                                    UNKNOWN_SPAN,
                                    RuntimeErrorKind::TaskResultTypeMismatch,
                                )),
                            );
                            return;
                        }
                        None => {
                            self.state.settle_task(
                                task,
                                Err(RuntimeError::at(
                                    suspending_function.module,
                                    UNKNOWN_SPAN,
                                    RuntimeErrorKind::UnknownTask,
                                )),
                            );
                            return;
                        }
                    };
                    match dependency_state {
                        RuntimeTaskState::Fulfilled(value) => {
                            frame.resume_value = Some(Ok(value));
                            let record = self.state.tasks.get_mut(task).unwrap();
                            record.continuation = Some(TaskContinuation::Interpreted(frame));
                            record.state = RuntimeTaskState::Runnable;
                        }
                        #[cfg(feature = "solution-native-baseline")]
                        RuntimeTaskState::FulfilledNative(_) => {
                            frame.resume_value =
                                Some(self.state.settled_task_result(dependency).unwrap_or_else(
                                    || {
                                        Err(RuntimeError::global(
                                            RuntimeErrorKind::InvalidControlFlow,
                                        ))
                                    },
                                ));
                            let record = self.state.tasks.get_mut(task).unwrap();
                            record.continuation = Some(TaskContinuation::Interpreted(frame));
                            record.state = RuntimeTaskState::Runnable;
                        }
                        RuntimeTaskState::Failed(error) => {
                            frame.resume_value = Some(Err(error));
                            let record = self.state.tasks.get_mut(task).unwrap();
                            record.continuation = Some(TaskContinuation::Interpreted(frame));
                            record.state = RuntimeTaskState::Runnable;
                        }
                        RuntimeTaskState::Pending
                        | RuntimeTaskState::Runnable
                        | RuntimeTaskState::Running
                        | RuntimeTaskState::Waiting => {
                            let record = self.state.tasks.get_mut(task).unwrap();
                            record.continuation = Some(TaskContinuation::Interpreted(frame));
                            record.waiting_on = Some(dependency);
                            record.state = RuntimeTaskState::Waiting;
                            self.state
                                .tasks
                                .get_mut(dependency)
                                .unwrap()
                                .waiters
                                .push(task);
                            return;
                        }
                    }
                }
            }
        }
    }

    #[cfg(feature = "solution-native-baseline")]
    fn advance_native_task(
        &mut self,
        task: TaskId,
        function: CfgFunctionIdentity,
        activation: crate::native_baseline::NativeActivation,
        entry: crate::native_abi::VjNativeStepFn,
    ) {
        advance_native_task_with_owner(
            self.program,
            &mut self.state,
            &mut *self.host,
            task,
            function,
            activation,
            entry,
        );
    }

    fn would_create_wait_cycle(&self, waiter: TaskId, dependency: TaskId) -> bool {
        let mut current = Some(dependency);
        while let Some(task) = current {
            if task == waiter {
                return true;
            }
            current = self
                .state
                .tasks
                .get(task)
                .and_then(|record| record.waiting_on);
        }
        false
    }

    fn value_matches_type(&self, value: &RuntimeValue, expected: TypeId) -> bool {
        if matches!(self.program.types().get(expected), Ok(TypeKind::Interface(_)))
            && matches!(value, RuntimeValue::Struct { .. })
        {
            return true;
        }
        runtime_value_matches_type(self.program.types(), &self.state.tasks, value, expected)
    }

    fn checked_cast_matches(
        &self,
        value: &RuntimeValue,
        expected: TypeId,
        module: ModuleId,
        span: Span,
    ) -> Result<bool, RuntimeError> {
        match self.program.types().get(expected) {
            Ok(TypeKind::Function { .. }) => self.callable_matches_type(value, expected, module, span),
            Ok(TypeKind::Array(element)) => {
                let RuntimeValue::Array(values) = value else { return Ok(false) };
                for value in values.iter() {
                    if !self.checked_cast_matches(value, *element, module, span)? {
                        return Ok(false);
                    }
                }
                Ok(true)
            }
            Ok(TypeKind::Optional(inner)) if !matches!(value, RuntimeValue::Null) => {
                self.checked_cast_matches(value, *inner, module, span)
            }
            Ok(TypeKind::Union(members)) => {
                for member in members {
                    if self.checked_cast_matches(value, *member, module, span)? {
                        return Ok(true);
                    }
                }
                Ok(false)
            }
            _ => Ok(runtime_value_matches_type(self.program.types(), &self.state.tasks, value, expected)),
        }
    }

    fn callable_matches_type(
        &self,
        value: &RuntimeValue,
        expected: TypeId,
        module: ModuleId,
        span: Span,
    ) -> Result<bool, RuntimeError> {
        let function = match value {
            RuntimeValue::Function(declaration) => self.state.function(declaration),
            RuntimeValue::Closure(handle) => {
                let RuntimeHeapObject::Closure { code, .. } =
                    self.state.heap.get(*handle).map_err(|_| {
                        RuntimeError::at(module, span, RuntimeErrorKind::InvalidHeapHandle)
                    })?
                else {
                    return Err(RuntimeError::at(
                        module,
                        span,
                        RuntimeErrorKind::InvalidHeapHandle,
                    ));
                };
                self.state.closure_function(code)
            }
            RuntimeValue::HostCallable(_) => None,
            _ => return Ok(false),
        };
        Ok(function.is_some_and(|function| {
            callable_signature_matches(self.program.types(), expected, function)
        }))
    }

    fn cancellation_is_requested(&self) -> bool {
        self.state
            .active_cancellation_scope
            .as_ref()
            .is_some_and(CancellationScope::is_cancelled)
    }

    fn initialize_modules(&mut self) -> Result<(), RuntimeError> {
        match &self.state.initialization {
            InitializationState::Initialized => return Ok(()),
            InitializationState::Failed(error) => return Err(error.clone()),
            InitializationState::Running => {
                return Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
            }
            InitializationState::Uninitialized => {}
        }
        self.state.initialization = InitializationState::Running;
        let result = self.initialize_modules_inner();
        self.state.initialization = match &result {
            Ok(()) => InitializationState::Initialized,
            Err(error) => InitializationState::Failed(error.clone()),
        };
        result
    }

    fn initialize_modules_inner(&mut self) -> Result<(), RuntimeError> {
        for module in self.program.modules.iter() {
            for constant in &module.constants {
                self.state
                    .globals
                    .insert(constant.declaration, constant_value(&constant.value));
            }
        }
        for module_id in self.program.initialization_order.iter() {
            let Some(module) = self
                .program
                .modules
                .iter()
                .find(|module| module.module == *module_id)
            else {
                return Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
            };
            if let Some(initializer) = &module.initializer {
                if !initializer.parameters.is_empty() {
                    return Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
                }
                self.state.call_depth = 0;
                self.state.call_depth += 1;
                let result = self.execute_function(initializer, Vec::new());
                self.state.call_depth -= 1;
                result?;
            }
        }
        Ok(())
    }

    fn invoke(
        &mut self,
        declaration: DeclarationId,
        arguments: Vec<RuntimeValue>,
    ) -> Result<RuntimeValue, RuntimeError> {
        let function = self.state.function(&declaration)
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::MissingFunction))?;
        self.invoke_cfg_function(function, arguments)
    }

    fn invoke_cfg_function(
        &mut self,
        function: &'program TypedCfgFunction,
        arguments: Vec<RuntimeValue>,
    ) -> Result<RuntimeValue, RuntimeError> {
        if self.state.call_depth >= MAX_ACTIVATION_DEPTH {
            return Err(RuntimeError::global(RuntimeErrorKind::RecursionLimit));
        }
        if function.asynchronous {
            let task = self.start_async_task(function, arguments, Vec::new())?;
            return Ok(RuntimeValue::Task(task));
        }
        self.state.call_depth += 1;
        let result = self.execute_function(function, arguments);
        self.state.call_depth -= 1;
        if self.state.call_depth == 0 {
            self.run_ready_tasks();
        }
        result
    }

    #[cfg(feature = "solution-tiered-jit")]
    fn try_execute_tiered(
        &mut self,
        function: &'program TypedCfgFunction,
        arguments: &[RuntimeValue],
    ) -> Option<RuntimeValue> {
        let result_is_int = function
            .result
            .and_then(|ty| self.program.types().get(ty).ok())
            .is_some_and(|kind| *kind == TypeKind::Builtin(BuiltinType::Int));
        if function.asynchronous
            || !function.captures.is_empty()
            || !result_is_int
            || arguments.len() != function.parameters.len()
        {
            return None;
        }
        let integer_arguments = arguments
            .iter()
            .map(|argument| match argument {
                RuntimeValue::Integer(value) => Some(*value),
                _ => None,
            })
            .collect::<Option<Vec<_>>>()?;
        let declaration = function.declaration?;
        #[cfg(feature = "execution-diagnostics")]
        {
            self.state.diagnostics.tiered_eligible_calls += 1;
        }

        if let Some(compiled) = self.tiered_code.get(&declaration) {
            if let Some(value) = compiled
                .call(&integer_arguments)
                .and_then(|value| value.as_integer())
            {
                #[cfg(feature = "execution-diagnostics")]
                {
                    self.state.diagnostics.tiered_native_calls += 1;
                }
                return Some(RuntimeValue::Integer(value));
            }
            self.tiered_rejected.insert(declaration);
            self.tiered_code.remove(&declaration);
            return None;
        }
        if self.tiered_rejected.contains(&declaration) {
            return None;
        }

        let should_compile = {
            let profile = self.tiered_profiles.entry(declaration).or_default();
            profile.calls = profile.calls.saturating_add(1);
            profile.calls >= TIERED_JIT_HOT_CALL_THRESHOLD
        };
        if !should_compile {
            return None;
        }

        #[cfg(feature = "execution-diagnostics")]
        {
            self.state.diagnostics.tiered_compile_attempts += 1;
        }

        // The compiler accepts only scalar checked-CFG operations, direct
        // calls, and local slots. Dynamic operations fail compilation and
        // remain in the interpreter tier. Integer arithmetic wraps in both
        // engines, so the native body remains valid as arguments change.
        let compiled =
            match crate::native_baseline::NativeCompiledFunction::compile(self.program, function) {
                Ok(compiled) => compiled,
                Err(_) => {
                    self.tiered_rejected.insert(declaration);
                    #[cfg(feature = "execution-diagnostics")]
                    {
                        self.state.diagnostics.tiered_compile_rejections += 1;
                    }
                    return None;
                }
            };
        let result = compiled
            .call(&integer_arguments)
            .and_then(|value| value.as_integer());
        let Some(result) = result else {
            self.tiered_rejected.insert(declaration);
            #[cfg(feature = "execution-diagnostics")]
            {
                self.state.diagnostics.tiered_compile_rejections += 1;
            }
            return None;
        };
        #[cfg(feature = "execution-diagnostics")]
        {
            self.state.diagnostics.tiered_compile_successes += 1;
            self.state.diagnostics.tiered_native_calls += 1;
        }
        self.tiered_code.insert(declaration, compiled);
        Some(RuntimeValue::Integer(result))
    }

    fn start_async_task(
        &mut self,
        function: &'program TypedCfgFunction,
        arguments: Vec<RuntimeValue>,
        captures: Vec<RuntimeValue>,
    ) -> Result<TaskId, RuntimeError> {
        let id = self
            .state
            .create_interpreted_task(function, arguments, captures)?;
        self.state.call_depth += 1;
        self.advance_task(id);
        self.state.call_depth -= 1;
        if self.state.call_depth == 0 {
            self.run_ready_tasks();
        }
        Ok(id)
    }

    fn execute_function(
        &mut self,
        function: &'program TypedCfgFunction,
        arguments: Vec<RuntimeValue>,
    ) -> Result<RuntimeValue, RuntimeError> {
        self.execute_function_with_captures(function, arguments, Vec::new())
    }

    fn execute_function_with_captures(
        &mut self,
        function: &'program TypedCfgFunction,
        arguments: Vec<RuntimeValue>,
        captures: Vec<RuntimeValue>,
    ) -> Result<RuntimeValue, RuntimeError> {
        let error = |span, kind| RuntimeError::at(function.module, span, kind);
        if function.asynchronous {
            return Err(error(
                UNKNOWN_SPAN,
                RuntimeErrorKind::AsyncExecutionNotImplemented,
            ));
        }
        let mut frame = self
            .state
            .take_execution_frame(function, arguments, captures)?;
        match self.run_frame_until_suspend(function, &mut frame, None)? {
            FrameOutcome::Returned(value) => Ok(value),
            FrameOutcome::StartAsyncCall { .. } => {
                Err(error(UNKNOWN_SPAN, RuntimeErrorKind::InvalidControlFlow))
            }
            FrameOutcome::Suspended {
                task: awaited_task, ..
            } => {
                let _awaited_task = awaited_task;
                Err(error(
                    UNKNOWN_SPAN,
                    RuntimeErrorKind::AsyncExecutionNotImplemented,
                ))
            }
        }
    }

    fn run_frame_until_suspend(
        &mut self,
        function: &'program TypedCfgFunction,
        frame: &mut ExecutionFrame,
        root_task: Option<TaskId>,
    ) -> Result<FrameOutcome<'program>, RuntimeError> {
        let base_callers = self.state.active_callers.len();
        let base_call_depth = self.state.call_depth;
        let mut active_function = function;
        let mut active_frame = std::mem::replace(frame, ExecutionFrame::default());
        let mut active_task = root_task;
        let mut dispatch_base_callers = base_callers;

        loop {
            let dispatch_base_call_depth = self.state.call_depth;
            match self.run_frame_dispatch(active_function, &mut active_frame, dispatch_base_callers)
            {
                Err(error) => {
                    self.state.active_callers.truncate(dispatch_base_callers);
                    self.state.call_depth = dispatch_base_call_depth;
                    if let Some(task) = active_task.filter(|task| Some(*task) != root_task) {
                        self.state.settle_task(task, Err(error));
                        self.restore_async_caller(
                            task,
                            &mut active_function,
                            &mut active_frame,
                            &mut active_task,
                            &mut dispatch_base_callers,
                        )?;
                        continue;
                    }
                    self.state.active_callers.truncate(base_callers);
                    self.state.call_depth = base_call_depth;
                    *frame = active_frame;
                    return Err(error);
                }
                Ok(FrameOutcome::StartAsyncCall {
                    caller_function,
                    function: child_function,
                    arguments,
                    captures,
                    type_bindings,
                    result,
                    module,
                    source,
                }) => {
                    // `run_frame_dispatch` can enter synchronous callees before
                    // reaching this async call. The frame belongs to the exact
                    // function at the call site, which may differ from the
                    // dispatcher's initial function.
                    active_function = caller_function;
                    #[cfg(feature = "execution-diagnostics")]
                    let child_setup_cpu_started = diagnostic_thread_cpu_now();
                    let child_setup = (|| {
                        if self.state.call_depth >= MAX_ACTIVATION_DEPTH {
                            return Err(RuntimeError::global(RuntimeErrorKind::RecursionLimit));
                        }
                        let mut child_frame =
                            self.state.take_execution_frame(child_function, arguments, captures)?;
                        child_frame.type_bindings = type_bindings;
                        Ok(child_frame)
                    })();
                    let child_frame = match child_setup {
                        Ok(setup) => setup,
                        Err(error) => {
                            if let Some(task) = active_task.filter(|task| Some(*task) != root_task)
                            {
                                self.state.settle_task(task, Err(error));
                                self.restore_async_caller(
                                    task,
                                    &mut active_function,
                                    &mut active_frame,
                                    &mut active_task,
                                    &mut dispatch_base_callers,
                                )?;
                                continue;
                            }
                            self.state.active_callers.truncate(base_callers);
                            self.state.call_depth = base_call_depth;
                            *frame = active_frame;
                            return Err(error);
                        }
                    };
                    let parent_scope = self.state.active_cancellation_scope.clone();
                    let child_task = match self
                        .state
                        .create_running_interpreted_task(child_function, parent_scope.clone(), &child_frame.type_bindings)
                    {
                        Ok(task) => task,
                        Err(error) => {
                            if let Some(task) = active_task.filter(|task| Some(*task) != root_task)
                            {
                                self.state.settle_task(task, Err(error));
                                self.restore_async_caller(
                                    task,
                                    &mut active_function,
                                    &mut active_frame,
                                    &mut active_task,
                                    &mut dispatch_base_callers,
                                )?;
                                continue;
                            }
                            self.state.active_callers.truncate(base_callers);
                            self.state.call_depth = base_call_depth;
                            *frame = active_frame;
                            return Err(error);
                        }
                    };
                    #[cfg(feature = "execution-diagnostics")]
                    if let (Some(caller), Some(callee)) = (
                        function_identity(caller_function),
                        function_identity(child_function),
                    ) {
                        self.state.note_interpreted_async_child_setup(
                            caller,
                            callee,
                            diagnostic_thread_cpu_elapsed_ns(child_setup_cpu_started),
                        );
                    }
                    let caller_frame =
                        std::mem::replace(&mut active_frame, ExecutionFrame::default());
                    self.state.active_callers.push(ActiveCaller {
                        function: active_function,
                        frame: caller_frame,
                        result: Some(result),
                        module,
                        source,
                        continuation: CallerContinuation::AsyncCall {
                            child_task,
                            parent_task: active_task,
                            parent_scope,
                            resume_base_callers: dispatch_base_callers,
                        },
                    });
                    self.state.call_depth += 1;
                    active_function = child_function;
                    active_frame = child_frame;
                    active_task = Some(child_task);
                    dispatch_base_callers = self.state.active_callers.len();
                }
                Ok(FrameOutcome::Returned(value)) => {
                    if let Some(task) = active_task.filter(|task| Some(*task) != root_task) {
                        let outcome = if self.cancellation_is_requested() {
                            Err(RuntimeError::global(RuntimeErrorKind::Cancelled))
                        } else {
                            let expected = self
                                .state
                                .tasks
                                .get(task)
                                .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::UnknownTask))?
                                .result_type;
                            if self.value_matches_type(&value, expected) {
                                Ok(value)
                            } else {
                                Err(RuntimeError::at(
                                    active_function.module,
                                    UNKNOWN_SPAN,
                                    RuntimeErrorKind::TaskResultTypeMismatch,
                                ))
                            }
                        };
                        self.state.settle_task(task, outcome);
                        self.restore_async_caller(
                            task,
                            &mut active_function,
                            &mut active_frame,
                            &mut active_task,
                            &mut dispatch_base_callers,
                        )?;
                        continue;
                    }
                    *frame = active_frame;
                    return Ok(FrameOutcome::Returned(value));
                }
                Ok(FrameOutcome::Suspended {
                    function: suspending_function,
                    task: awaited,
                    result_type,
                    block,
                }) => {
                    active_function = suspending_function;
                    if let Some(task) = active_task.filter(|task| Some(*task) != root_task) {
                        let suspending_frame =
                            std::mem::replace(&mut active_frame, ExecutionFrame::default());
                        match self.park_nested_task(
                            task,
                            active_function,
                            suspending_frame,
                            awaited,
                            result_type,
                            block,
                        ) {
                            Ok(NestedTaskSuspension::Resume(frame)) => {
                                active_frame = frame;
                            }
                            Ok(NestedTaskSuspension::Parked) => {
                                active_frame = ExecutionFrame::default();
                                self.restore_async_caller(
                                    task,
                                    &mut active_function,
                                    &mut active_frame,
                                    &mut active_task,
                                    &mut dispatch_base_callers,
                                )?;
                            }
                            Err(error) => {
                                self.state.settle_task(task, Err(error));
                                self.restore_async_caller(
                                    task,
                                    &mut active_function,
                                    &mut active_frame,
                                    &mut active_task,
                                    &mut dispatch_base_callers,
                                )?;
                            }
                        }
                        continue;
                    }
                    *frame = active_frame;
                    return Ok(FrameOutcome::Suspended {
                        function: active_function,
                        task: awaited,
                        result_type,
                        block,
                    });
                }
            }
        }
    }

    fn restore_async_caller(
        &mut self,
        child_task: TaskId,
        active_function: &mut &'program TypedCfgFunction,
        active_frame: &mut ExecutionFrame,
        active_task: &mut Option<TaskId>,
        dispatch_base_callers: &mut usize,
    ) -> Result<(), RuntimeError> {
        let caller = self
            .state
            .active_callers
            .pop()
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidControlFlow))?;
        let CallerContinuation::AsyncCall {
            child_task: expected_child,
            parent_task,
            parent_scope,
            resume_base_callers,
        } = caller.continuation
        else {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
        };
        if expected_child != child_task {
            return Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
        }
        let result = caller
            .result
            .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidControlFlow))?;
        let value = RuntimeValue::Task(child_task);
        let expected = caller.frame.type_bindings.resolve(self.program.types(), result.ty);
        if !self.value_matches_type(&value, expected) {
            return Err(RuntimeError::at(
                caller.module,
                caller.source,
                RuntimeErrorKind::CallResultTypeMismatch,
            ));
        }
        self.state.call_depth = self.state.call_depth.saturating_sub(1);
        self.state.active_cancellation_scope = parent_scope;
        *active_function = caller.function;
        *active_frame = caller.frame;
        if !active_frame.values.insert(result.id, value) {
            return Err(RuntimeError::at(
                caller.module,
                caller.source,
                RuntimeErrorKind::InvalidControlFlow,
            ));
        }
        *active_task = parent_task;
        *dispatch_base_callers = resume_base_callers;
        Ok(())
    }

    fn park_nested_task(
        &mut self,
        task: TaskId,
        function: &'program TypedCfgFunction,
        mut frame: ExecutionFrame,
        awaited: RuntimeValue,
        result_type: TypeId,
        block: CfgBlockId,
    ) -> Result<NestedTaskSuspension, RuntimeError> {
        let Some(liveness) = function_identity(function)
            .and_then(|identity| self.state.suspension_liveness.get(&(identity, block)))
        else {
            return Err(RuntimeError::at(
                function.module,
                UNKNOWN_SPAN,
                RuntimeErrorKind::InvalidControlFlow,
            ));
        };
        frame.retain_suspension_slots(liveness);
        let RuntimeValue::Task(dependency) = awaited else {
            return Err(RuntimeError::at(
                function.module,
                UNKNOWN_SPAN,
                RuntimeErrorKind::ExpectedTask,
            ));
        };
        if self.would_create_wait_cycle(task, dependency) {
            return Err(RuntimeError::at(
                function.module,
                UNKNOWN_SPAN,
                RuntimeErrorKind::CyclicAwait,
            ));
        }
        let dependency_state = match self.state.tasks.get(dependency) {
            Some(record) if record.result_type == result_type => record.state.clone(),
            Some(_) => {
                return Err(RuntimeError::at(
                    function.module,
                    UNKNOWN_SPAN,
                    RuntimeErrorKind::TaskResultTypeMismatch,
                ));
            }
            None => {
                return Err(RuntimeError::at(
                    function.module,
                    UNKNOWN_SPAN,
                    RuntimeErrorKind::UnknownTask,
                ));
            }
        };
        match dependency_state {
            RuntimeTaskState::Fulfilled(value) => {
                frame.resume_value = Some(Ok(value));
                Ok(NestedTaskSuspension::Resume(frame))
            }
            #[cfg(feature = "solution-native-baseline")]
            RuntimeTaskState::FulfilledNative(_) => {
                frame.resume_value = Some(
                    self.state
                        .settled_task_result(dependency)
                        .unwrap_or_else(|| {
                            Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow))
                        }),
                );
                Ok(NestedTaskSuspension::Resume(frame))
            }
            RuntimeTaskState::Failed(error) => {
                frame.resume_value = Some(Err(error));
                Ok(NestedTaskSuspension::Resume(frame))
            }
            RuntimeTaskState::Pending
            | RuntimeTaskState::Runnable
            | RuntimeTaskState::Running
            | RuntimeTaskState::Waiting => {
                let Some(record) = self.state.tasks.get_mut(task) else {
                    return Err(RuntimeError::global(RuntimeErrorKind::UnknownTask));
                };
                record.continuation = Some(TaskContinuation::Interpreted(frame));
                record.waiting_on = Some(dependency);
                record.state = RuntimeTaskState::Waiting;
                self.state
                    .tasks
                    .get_mut(dependency)
                    .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::UnknownTask))?
                    .waiters
                    .push(task);
                Ok(NestedTaskSuspension::Parked)
            }
        }
    }

    fn route_language_throw(
        &mut self,
        mut function: &'program TypedCfgFunction,
        frame: &mut ExecutionFrame,
        base_callers: usize,
        error: RuntimeError,
    ) -> Result<&'program TypedCfgFunction, RuntimeError> {
        if error.thrown_value().is_none() || frame.cancellation_unwinding {
            return Err(error);
        }
        loop {
            if let Some(target) = frame.current.and_then(|current| function.blocks.get(current.0))
                .and_then(|block| block.exception_target)
            {
                frame.predecessor = frame.current;
                frame.current = Some(target);
                frame.next_instruction = 0;
                frame.pending_exception = Some(error);
                return Ok(function);
            }
            if self.state.active_callers.len() == base_callers {
                return Err(error);
            }
            let caller = self.state.active_callers.pop().ok_or_else(|| {
                RuntimeError::global(RuntimeErrorKind::InvalidControlFlow)
            })?;
            if !matches!(caller.continuation, CallerContinuation::Synchronous) {
                return Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
            }
            self.state.recycle_execution_frame(std::mem::take(frame));
            self.state.call_depth = self.state.call_depth.saturating_sub(1);
            function = caller.function;
            *frame = caller.frame;
        }
    }

    pub(crate) fn enable_debugger(&mut self, debugger: crate::debugger::Debugger) {
        self.debugger = Some(debugger);
    }

    fn debug_instruction(
        &mut self,
        function: &TypedCfgFunction,
        frame: &ExecutionFrame,
        source: Span,
    ) -> Result<(), RuntimeError> {
        let Some(debugger) = self.debugger.as_mut() else { return Ok(()) };
        let Some(location) = debugger.location(function.module, source.start) else { return Ok(()) };
        let depth = self.state.active_callers.len() + 1;
        let Some(reason) = debugger.stop_reason(function, location, depth) else { return Ok(()) };
        let debugger = self.debugger.as_ref().unwrap();
        let frame_info = |function: &TypedCfgFunction, frame: &ExecutionFrame, location| {
            let name = function.method_name.as_deref().or_else(|| {
                function.declaration.and_then(|declaration| self.program.diagnostic_function_name(declaration))
            }).unwrap_or("<closure>");
            let locals = function.locals.iter().filter_map(|local| {
                let name = debugger.name(local.binding)?;
                let value = self.load_local(&frame.locals, local.slot, function.module, source).ok()?;
                Some((name.to_owned(), display_value(&value)))
            }).collect();
            crate::debugger::DebugFrame { location, name: name.to_owned(), locals }
        };
        let mut frames = vec![frame_info(function, frame, location)];
        frames.extend(self.state.active_callers.iter().rev().filter_map(|caller| {
            let location = debugger.location(caller.function.module, caller.source.start)?;
            Some(frame_info(caller.function, &caller.frame, location))
        }));
        match self.debugger.as_mut().unwrap().interact(reason, &frames) {
            Ok(true) => Ok(()),
            Ok(false) => Err(RuntimeError::global(RuntimeErrorKind::Cancelled)),
            Err(error) => Err(RuntimeError::global(RuntimeErrorKind::HostFailure(error.to_string()))),
        }
    }

    fn run_frame_dispatch(
        &mut self,
        function: &'program TypedCfgFunction,
        frame: &mut ExecutionFrame,
        base_callers: usize,
    ) -> Result<FrameOutcome<'program>, RuntimeError> {
        let mut active_function = function;
        'dispatch: loop {
            if frame.next_instruction == 0 {
                if self.cancellation_is_requested() && !frame.cancellation_unwinding {
                    if let Some(target) = frame.cancellation_target.take() {
                        frame.current = Some(target);
                        frame.cancellation_unwinding = true;
                        continue 'dispatch;
                    }
                    return Err(RuntimeError::at(
                        active_function.module,
                        UNKNOWN_SPAN,
                        RuntimeErrorKind::Cancelled,
                    ));
                }
                if !self.cancellation_is_requested() {
                    frame.cancellation_target = None;
                }
            }
            let current = frame.current.ok_or_else(|| {
                RuntimeError::at(
                    active_function.module,
                    UNKNOWN_SPAN,
                    RuntimeErrorKind::InvalidControlFlow,
                )
            })?;
            let block = active_function.blocks.get(current.0).ok_or_else(|| {
                RuntimeError::at(
                    active_function.module,
                    UNKNOWN_SPAN,
                    RuntimeErrorKind::InvalidControlFlow,
                )
            })?;
            if block.id != current {
                return Err(RuntimeError::at(
                    active_function.module,
                    UNKNOWN_SPAN,
                    RuntimeErrorKind::InvalidControlFlow,
                ));
            }

            if block.instructions.is_empty()
                && let Some(source) = self.debugger.as_ref().and_then(|debugger| debugger.empty_entry_span(active_function))
            {
                self.debug_instruction(active_function, frame, source)?;
            }

            loop {
                let Some(instruction) = block.instructions.get(frame.next_instruction) else {
                    break;
                };
                if self.debugger.is_some() {
                    self.debug_instruction(active_function, frame, instruction.source)?;
                }
                #[cfg(feature = "execution-diagnostics")]
                {
                    self.state.diagnostics.cfg_instructions += 1;
                    if matches!(&instruction.kind, CfgInstructionKind::Call { .. }) {
                        self.state.diagnostics.cfg_calls += 1;
                    }
                }
                if let CfgInstructionKind::Call { callee, arguments } = &instruction.kind {
                    let callee_value = frame.values.get(&callee.id).ok_or_else(|| {
                        RuntimeError::at(
                            active_function.module,
                            instruction.source,
                            RuntimeErrorKind::MissingValue,
                        )
                    })?;
                    #[cfg(feature = "solution-tiered-jit")]
                    let target = match callee_value {
                        RuntimeValue::Function(declaration) => self
                            .state
                            .function(declaration)
                            .map(|function| (function, Vec::new())),
                        RuntimeValue::Closure(handle) => {
                            let (function, captures) = self.closure_target(
                                *handle,
                                active_function.module,
                                instruction.source,
                            )?;
                            Some((function, captures))
                        }
                        _ => None,
                    };
                    #[cfg(not(feature = "solution-tiered-jit"))]
                    let target = match callee_value {
                        RuntimeValue::Function(declaration) => self
                            .state
                            .function(declaration)
                            .map(|function| (function, Vec::new())),
                        RuntimeValue::Closure(handle) => Some(self.closure_parts(
                            *handle,
                            active_function.module,
                            instruction.source,
                        )?),
                        _ => None,
                    };
                    if let Some((callee_function, capture_values)) = target {
                        let type_bindings = RuntimeTypeBindings::from_call(
                            self.program.types(), callee_function, callee.ty, &frame.type_bindings,
                        )?;
                        if !callee_function.asynchronous {
                            if self.state.call_depth >= MAX_ACTIVATION_DEPTH {
                                return Err(RuntimeError::global(RuntimeErrorKind::RecursionLimit));
                            }
                            #[cfg(feature = "solution-tiered-jit")]
                            let mut child_frame = {
                                let argument_values = arguments
                                    .iter()
                                    .map(|argument| {
                                        self.take_or_clone_value(
                                            &mut frame.values,
                                            argument.value,
                                            argument.transfer,
                                            active_function.module,
                                            instruction.source,
                                        )
                                    })
                                    .collect::<Result<Vec<_>, _>>()?;
                                if let Some(value) =
                                    self.try_execute_tiered(callee_function, &argument_values)
                                {
                                    let Some(result) = instruction.result else {
                                        return Err(RuntimeError::at(
                                            active_function.module,
                                            instruction.source,
                                            RuntimeErrorKind::InvalidControlFlow,
                                        ));
                                    };
                                    frame.next_instruction += 1;
                                    if !frame.values.insert(result.id, value) {
                                        return Err(RuntimeError::at(
                                            active_function.module,
                                            instruction.source,
                                            RuntimeErrorKind::InvalidControlFlow,
                                        ));
                                    }
                                    continue;
                                }
                                self.state.take_execution_frame_from_iter(
                                    callee_function,
                                    argument_values.into_iter().map(Ok),
                                    capture_values,
                                )?
                            };
                            #[cfg(not(feature = "solution-tiered-jit"))]
                            let mut child_frame = {
                                let argument_values = arguments.iter().map(|argument| {
                                    take_or_clone_frame_value(
                                        &mut frame.values,
                                        argument.value,
                                        argument.transfer,
                                        active_function.module,
                                        instruction.source,
                                    )
                                });
                                self.state.take_execution_frame_from_iter(
                                    callee_function,
                                    argument_values,
                                    capture_values,
                                )?
                            };
                            child_frame.type_bindings = type_bindings;
                            frame.next_instruction += 1;
                            let caller_frame = std::mem::replace(frame, child_frame);
                            self.state.active_callers.push(ActiveCaller {
                                function: active_function,
                                frame: caller_frame,
                                result: instruction.result,
                                module: active_function.module,
                                source: instruction.source,
                                continuation: CallerContinuation::Synchronous,
                            });
                            self.state.call_depth += 1;
                            active_function = callee_function;
                            continue 'dispatch;
                        }

                        if callee_function.asynchronous {
                            let Some(result) = instruction.result else {
                                return Err(RuntimeError::at(
                                    active_function.module,
                                    instruction.source,
                                    RuntimeErrorKind::InvalidControlFlow,
                                ));
                            };
                            let argument_values = arguments
                                .iter()
                                .map(|argument| {
                                    self.take_or_clone_value(
                                        &mut frame.values,
                                        argument.value,
                                        argument.transfer,
                                        active_function.module,
                                        instruction.source,
                                    )
                                })
                                .collect::<Result<Vec<_>, _>>()?;
                            frame.next_instruction += 1;
                            return Ok(FrameOutcome::StartAsyncCall {
                                caller_function: active_function,
                                function: callee_function,
                                arguments: argument_values,
                                captures: capture_values,
                                type_bindings,
                                result,
                                module: active_function.module,
                                source: instruction.source,
                            });
                        }

                        let callee_value = callee_value.clone();
                        let argument_values = arguments
                            .iter()
                            .map(|argument| {
                                self.take_or_clone_value(
                                    &mut frame.values,
                                    argument.value,
                                    argument.transfer,
                                    active_function.module,
                                    instruction.source,
                                )
                            })
                            .collect::<Result<Vec<_>, _>>()?;
                        frame.next_instruction += 1;
                        let result_type = instruction.result.map(|result| {
                            frame.type_bindings.resolve(self.program.types(), result.ty)
                        });
                        let caller_frame = std::mem::take(frame);
                        self.state.active_callers.push(ActiveCaller {
                            function: active_function,
                            frame: caller_frame,
                            result: instruction.result,
                            module: active_function.module,
                            source: instruction.source,
                            continuation: CallerContinuation::Synchronous,
                        });
                        let call_result = self.call_value(
                            callee_value,
                            argument_values,
                            active_function.module,
                            instruction.source,
                            result_type,
                        );
                        let caller = self.state.active_callers.pop().ok_or_else(|| {
                            RuntimeError::global(RuntimeErrorKind::InvalidControlFlow)
                        })?;
                        if !matches!(caller.continuation, CallerContinuation::Synchronous) {
                            return Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
                        }
                        active_function = caller.function;
                        *frame = caller.frame;
                        let value = match call_result {
                            Ok(value) => value,
                            Err(error) => {
                                active_function = self.route_language_throw(active_function, frame, base_callers, error)?;
                                continue 'dispatch;
                            }
                        };
                        let Some(result) = caller.result else {
                            return Err(RuntimeError::at(
                                caller.module,
                                caller.source,
                                RuntimeErrorKind::InvalidControlFlow,
                            ));
                        };
                        if !frame.values.insert(result.id, value) {
                            return Err(RuntimeError::at(
                                active_function.module,
                                instruction.source,
                                RuntimeErrorKind::InvalidControlFlow,
                            ));
                        }
                        continue 'dispatch;
                    }
                }

                if let CfgInstructionKind::MakeClosure { captures, .. } = &instruction.kind {
                    let pending_allocations = captures
                        .iter()
                        .filter(|capture| {
                            capture.mode == CaptureMode::SharedCell
                                && !matches!(
                                    frame.locals.get(capture.slot),
                                    Some(RuntimeValue::Cell(_))
                                )
                        })
                        .count()
                        .saturating_add(1);
                    self.maybe_collect_runtime_at_safepoint(Some(frame), pending_allocations)?;
                }

                if let Err(error) = self.execute_instruction(active_function, instruction, frame) {
                    active_function = self.route_language_throw(active_function, frame, base_callers, error)?;
                    continue 'dispatch;
                }
                frame.next_instruction += 1;
                continue;
            }

            #[cfg(feature = "execution-diagnostics")]
            {
                self.state.diagnostics.cfg_terminators += 1;
            }
            frame.next_instruction = 0;
            match &block.terminator {
                CfgTerminator::Jump(target) => {
                    frame.predecessor = Some(current);
                    frame.current = Some(*target);
                }
                CfgTerminator::Branch {
                    condition,
                    if_true,
                    if_false,
                } => {
                    let condition = self.value(
                        &frame.values,
                        *condition,
                        active_function.module,
                        UNKNOWN_SPAN,
                    )?;
                    let RuntimeValue::Boolean(condition) = condition else {
                        return Err(RuntimeError::at(
                            active_function.module,
                            UNKNOWN_SPAN,
                            RuntimeErrorKind::InvalidOperand,
                        ));
                    };
                    let target = if condition { *if_true } else { *if_false };
                    frame.predecessor = Some(current);
                    frame.current = Some(target);
                }
                CfgTerminator::ForEachArray {
                    iterable,
                    slot,
                    body,
                    exit,
                } => {
                    let iterable = self.value(
                        &frame.values,
                        *iterable,
                        active_function.module,
                        UNKNOWN_SPAN,
                    )?;
                    let RuntimeValue::Array(values) = iterable else {
                        return Err(RuntimeError::at(
                            active_function.module,
                            UNKNOWN_SPAN,
                            RuntimeErrorKind::InvalidOperand,
                        ));
                    };
                    let index = frame.array_iterations.get(&current).copied().unwrap_or(0);
                    if let Some(value) = values.get(index) {
                        if !frame.locals.set(*slot, value.clone()) {
                            return Err(RuntimeError::at(
                                active_function.module,
                                UNKNOWN_SPAN,
                                RuntimeErrorKind::InvalidControlFlow,
                            ));
                        }
                        let next = index.checked_add(1).ok_or_else(|| {
                            RuntimeError::at(
                                active_function.module,
                                UNKNOWN_SPAN,
                                RuntimeErrorKind::InvalidIndex,
                            )
                        })?;
                        frame.array_iterations.insert(current, next);
                        frame.predecessor = Some(current);
                        frame.current = Some(*body);
                    } else {
                        frame.array_iterations.remove(&current);
                        frame.predecessor = Some(current);
                        frame.current = Some(*exit);
                    }
                }
                CfgTerminator::EnumMatch {
                    value,
                    declaration,
                    targets,
                    wildcard,
                } => {
                    let value =
                        self.value(&frame.values, *value, active_function.module, UNKNOWN_SPAN)?;
                    let RuntimeValue::Enum {
                        declaration: actual_declaration,
                        variant,
                        ref payload,
                    } = value
                    else {
                        return Err(RuntimeError::at(
                            active_function.module,
                            UNKNOWN_SPAN,
                            RuntimeErrorKind::InvalidEnumValue,
                        ));
                    };
                    if actual_declaration != *declaration
                        || self
                            .program
                            .enum_variant_payload_count(actual_declaration, variant)
                            .is_none_or(|expected| expected != payload.len())
                    {
                        return Err(RuntimeError::at(
                            active_function.module,
                            UNKNOWN_SPAN,
                            RuntimeErrorKind::InvalidEnumValue,
                        ));
                    }
                    let target = targets
                        .get(variant)
                        .copied()
                        .flatten()
                        .or(*wildcard)
                        .ok_or_else(|| {
                            RuntimeError::at(
                                active_function.module,
                                UNKNOWN_SPAN,
                                RuntimeErrorKind::InvalidEnumValue,
                            )
                        })?;
                    frame.predecessor = Some(current);
                    frame.current = Some(target);
                }
                CfgTerminator::Return(value) => {
                    let value = value.map_or(Ok(RuntimeValue::Null), |value| {
                        self.value(&frame.values, value, active_function.module, UNKNOWN_SPAN)
                    })?;
                    frame.current = None;
                    if self.state.active_callers.len() == base_callers {
                        return Ok(FrameOutcome::Returned(value));
                    }
                    let caller = self.state.active_callers.pop().ok_or_else(|| {
                        RuntimeError::global(RuntimeErrorKind::InvalidControlFlow)
                    })?;
                    if !matches!(caller.continuation, CallerContinuation::Synchronous) {
                        return Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow));
                    }
                    self.state.recycle_execution_frame(std::mem::take(frame));
                    self.state.call_depth = self.state.call_depth.saturating_sub(1);
                    active_function = caller.function;
                    *frame = caller.frame;
                    let Some(result) = caller.result else {
                        return Err(RuntimeError::at(
                            caller.module,
                            caller.source,
                            RuntimeErrorKind::InvalidControlFlow,
                        ));
                    };
                    let expected = frame.type_bindings.resolve(self.program.types(), result.ty);
                    if !self.value_matches_type(&value, expected) {
                        return Err(RuntimeError::at(
                            caller.module,
                            caller.source,
                            RuntimeErrorKind::CallResultTypeMismatch,
                        ));
                    }
                    if !frame.values.insert(result.id, value) {
                        return Err(RuntimeError::at(
                            caller.module,
                            caller.source,
                            RuntimeErrorKind::InvalidControlFlow,
                        ));
                    }
                    continue 'dispatch;
                }
                CfgTerminator::Failure(value) => {
                    let thrown = self.value(&frame.values, *value, active_function.module, UNKNOWN_SPAN)?;
                    let error = RuntimeError::language_throw(active_function.module, UNKNOWN_SPAN, thrown);
                    active_function = self.route_language_throw(active_function, frame, base_callers, error)?;
                }
                CfgTerminator::Catch(arms) => {
                    let error = frame.pending_exception.take()
                        .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidControlFlow))?;
                    let value = error.thrown_value()
                        .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::InvalidControlFlow))?;
                    for arm in arms {
                        if let Some(filter) = arm.filter
                            && !self.checked_cast_matches(value, frame.type_bindings.resolve(self.program.types(), filter),
                                active_function.module, UNKNOWN_SPAN)?
                        {
                            continue;
                        }
                        if let Some(slot) = arm.binding {
                            self.store_local(&mut frame.locals, slot, value.clone(), active_function.module, UNKNOWN_SPAN)?;
                        }
                        frame.predecessor = Some(current);
                        frame.current = Some(arm.target);
                        continue 'dispatch;
                    }
                    active_function = self.route_language_throw(active_function, frame, base_callers, error)?;
                }
                CfgTerminator::Suspend {
                    task,
                    result_type,
                    resume,
                    cancel,
                    ..
                } => {
                    let task =
                        self.value(&frame.values, *task, active_function.module, UNKNOWN_SPAN)?;
                    if self.state.active_callers.len() != base_callers {
                        return Err(RuntimeError::at(
                            active_function.module,
                            UNKNOWN_SPAN,
                            RuntimeErrorKind::InvalidControlFlow,
                        ));
                    }
                    frame.predecessor = Some(current);
                    frame.current = Some(*resume);
                    frame.cancellation_target = Some(*cancel);
                    return Ok(FrameOutcome::Suspended {
                        function: active_function,
                        task,
                        result_type: frame.type_bindings.resolve(self.program.types(), *result_type),
                        block: current,
                    });
                }
                CfgTerminator::Cancelled => {
                    frame.cancellation_unwinding = false;
                    return Err(RuntimeError::at(
                        active_function.module,
                        UNKNOWN_SPAN,
                        RuntimeErrorKind::Cancelled,
                    ));
                }
                CfgTerminator::Unreachable => {
                    return Err(RuntimeError::at(
                        active_function.module,
                        UNKNOWN_SPAN,
                        RuntimeErrorKind::InvalidControlFlow,
                    ));
                }
            }
        }
    }

    fn execute_instruction(
        &mut self,
        function: &'program TypedCfgFunction,
        instruction: &CfgInstruction,
        frame: &mut ExecutionFrame,
    ) -> Result<(), RuntimeError> {
        let predecessor = frame.predecessor;
        let locals = &mut frame.locals;
        let values = &mut frame.values;
        let array_iterations = &mut frame.array_iterations;
        let resume_value = &mut frame.resume_value;
        let type_bindings = &frame.type_bindings;
        let fail = |kind| RuntimeError::at(function.module, instruction.source, kind);
        let produced = match &instruction.kind {
            CfgInstructionKind::Literal(literal) => Some(match literal {
                CfgLiteral::Integer(text) => RuntimeValue::Integer(
                    parse_integer(text).ok_or_else(|| fail(RuntimeErrorKind::InvalidLiteral))?,
                ),
                CfgLiteral::Float(text) => RuntimeValue::Float(
                    text.replace('_', "")
                        .parse()
                        .map_err(|_| fail(RuntimeErrorKind::InvalidLiteral))?,
                ),
                CfgLiteral::String(text) => RuntimeValue::String(Arc::clone(text)),
                CfgLiteral::Boolean(value) => RuntimeValue::Boolean(*value),
                CfgLiteral::Null => RuntimeValue::Null,
                CfgLiteral::Undefined => RuntimeValue::Undefined,
            }),
            CfgInstructionKind::LoadResolved(resolved) => {
                Some(self.load_resolved(*resolved, function.module, instruction.source)?)
            }
            CfgInstructionKind::LocalInitialized(slot) => {
                Some(RuntimeValue::Boolean(locals.get(*slot).is_some()))
            }
            CfgInstructionKind::LoadLocal(slot) => {
                Some(self.load_local(locals, *slot, function.module, instruction.source)?)
            }
            CfgInstructionKind::StoreLocal { slot, value } => {
                let value = self.value(values, *value, function.module, instruction.source)?;
                self.store_local(locals, *slot, value, function.module, instruction.source)?;
                None
            }
            CfgInstructionKind::ArrayAppend { slot, value } => {
                let value = self.value(values, *value, function.module, instruction.source)?;
                self.append_array_binding(function, locals, *slot, value, instruction.source)?;
                Some(RuntimeValue::Null)
            }
            CfgInstructionKind::ArraySet { slot, index, value } => {
                let index = self.value(values, *index, function.module, instruction.source)?;
                let value = self.value(values, *value, function.module, instruction.source)?;
                Some(self.set_array_element_binding(
                    function,
                    locals,
                    *slot,
                    index,
                    value,
                    instruction.source,
                )?)
            }
            CfgInstructionKind::StructSet {
                slot,
                name,
                field_index,
                value,
            } => {
                let value = self.value(values, *value, function.module, instruction.source)?;
                let field_type = instruction.result.map(|result| result.ty).ok_or_else(|| {
                    RuntimeError::at(
                        function.module,
                        instruction.source,
                        RuntimeErrorKind::InvalidControlFlow,
                    )
                })?;
                Some(self.set_struct_field_binding(
                    function,
                    locals,
                    *slot,
                    name,
                    *field_index,
                    value,
                    field_type,
                    instruction.source,
                )?)
            }
            CfgInstructionKind::ArrayReplace {
                receiver,
                index,
                value,
            } => {
                let receiver =
                    self.value(values, *receiver, function.module, instruction.source)?;
                let index = self.value(values, *index, function.module, instruction.source)?;
                let value = self.value(values, *value, function.module, instruction.source)?;
                let Some(result) = instruction.result else {
                    return Err(fail(RuntimeErrorKind::InvalidControlFlow));
                };
                let TypeKind::Array(element_type) = self
                    .program
                    .types()
                    .get(result.ty)
                    .map_err(|_| fail(RuntimeErrorKind::InvalidControlFlow))?
                else {
                    return Err(fail(RuntimeErrorKind::InvalidControlFlow));
                };
                let RuntimeValue::Integer(index) = index else {
                    return Err(fail(RuntimeErrorKind::InvalidOperand));
                };
                let index =
                    usize::try_from(index).map_err(|_| fail(RuntimeErrorKind::InvalidIndex))?;
                if !runtime_value_matches_type(
                    self.program.types(),
                    &self.state.tasks,
                    &value,
                    *element_type,
                ) {
                    return Err(fail(RuntimeErrorKind::InvalidOperand));
                }
                let RuntimeValue::Array(mut values) = receiver else {
                    return Err(fail(RuntimeErrorKind::InvalidOperand));
                };
                let Some(target) = Arc::make_mut(&mut values).get_mut(index) else {
                    return Err(fail(RuntimeErrorKind::InvalidIndex));
                };
                *target = value;
                Some(RuntimeValue::Array(values))
            }
            CfgInstructionKind::StructReplace {
                receiver,
                name,
                field_index,
                field_type,
                value,
            } => {
                let receiver =
                    self.value(values, *receiver, function.module, instruction.source)?;
                let value = self.value(values, *value, function.module, instruction.source)?;
                let Some(result) = instruction.result else {
                    return Err(fail(RuntimeErrorKind::InvalidControlFlow));
                };
                if !runtime_value_matches_type(
                    self.program.types(),
                    &self.state.tasks,
                    &receiver,
                    result.ty,
                ) || !runtime_value_matches_type(
                    self.program.types(),
                    &self.state.tasks,
                    &value,
                    *field_type,
                ) {
                    return Err(fail(RuntimeErrorKind::InvalidStructValue));
                }
                let RuntimeValue::Struct {
                    declaration,
                    type_arguments,
                    fields,
                } = receiver
                else {
                    return Err(fail(RuntimeErrorKind::InvalidStructValue));
                };
                let mut fields = fields.to_vec();
                let Some((field_name, target)) = fields.get_mut(*field_index) else {
                    return Err(fail(RuntimeErrorKind::MissingStructField));
                };
                if field_name != name {
                    return Err(fail(RuntimeErrorKind::InvalidStructValue));
                }
                *target = value;
                Some(RuntimeValue::Struct {
                    declaration,
                    type_arguments,
                    fields: Arc::from(fields),
                })
            }
            CfgInstructionKind::StoreGlobal { declaration, value } => {
                let expected_type = self
                    .program
                    .global_type(declaration)
                    .ok_or_else(|| fail(RuntimeErrorKind::InvalidControlFlow))?;
                let value = self.value(values, *value, function.module, instruction.source)?;
                self.state
                    .store_global_value(self.program, *declaration, value, expected_type)?;
                None
            }
            CfgInstructionKind::ClearArrayIteration(header) => {
                array_iterations.remove(header);
                None
            }
            CfgInstructionKind::Unary { operator, operand } => {
                let operand =
                    Self::borrow_value(values, *operand, function.module, instruction.source)?;
                Some(unary(operator, operand).map_err(&fail)?)
            }
            CfgInstructionKind::OptionalWrap(operand) => {
                Some(self.value(values, *operand, function.module, instruction.source)?)
            }
            CfgInstructionKind::OptionalUnwrap(operand) => {
                match self.value(values, *operand, function.module, instruction.source)? {
                    RuntimeValue::Null => return Err(fail(RuntimeErrorKind::InvalidOperand)),
                    value => Some(value),
                }
            }
            CfgInstructionKind::Binary {
                operator,
                left,
                right,
            } => {
                let dynamic_equality = matches!(operator.as_str(), "==" | "!=")
                    && [left.ty, right.ty].iter().any(|ty| {
                        matches!(self.program.types().get(*ty), Ok(TypeKind::Builtin(BuiltinType::Any)))
                    });
                let left = Self::borrow_value(values, *left, function.module, instruction.source)?;
                let right = Self::borrow_value(values, *right, function.module, instruction.source)?;
                if dynamic_equality && (matches!(left, RuntimeValue::Null) || matches!(right, RuntimeValue::Null)) {
                    let equal = matches!(left, RuntimeValue::Null | RuntimeValue::Undefined)
                        && matches!(right, RuntimeValue::Null | RuntimeValue::Undefined);
                    Some(RuntimeValue::Boolean(equal == (operator == "==")))
                } else {
                    Some(binary(operator, left, right).map_err(&fail)?)
                }
            }
            CfgInstructionKind::Call { callee, arguments } => {
                let callee = self.value(values, *callee, function.module, instruction.source)?;
                let arguments = arguments
                    .iter()
                    .map(|argument| {
                        self.take_or_clone_value(
                            values,
                            argument.value,
                            argument.transfer,
                            function.module,
                            instruction.source,
                        )
                    })
                    .collect::<Result<Vec<_>, _>>()?;
                Some(self.call_value(
                    callee,
                    arguments,
                    function.module,
                    instruction.source,
                    instruction.result.map(|result| type_bindings.resolve(self.program.types(), result.ty)),
                )?)
            }
            CfgInstructionKind::InterfaceCall { direct_method, interface, implementation_target, method, receiver, arguments } => {
                let receiver_value = self.value(values, *receiver, function.module, instruction.source)?;
                let RuntimeValue::Struct { declaration, .. } = &receiver_value else {
                    return Err(fail(RuntimeErrorKind::InvalidOperand));
                };
                let target = self.program.modules.iter().flat_map(|module| &module.functions)
                    .find(|candidate| candidate.implementation_target == Some(*declaration)
                        && interface.is_none_or(|interface| candidate.implementation_interface.is_none() || candidate.implementation_interface == Some(interface))
                        && implementation_target.is_none_or(|target| candidate.implementation_target == Some(target))
                        && candidate.method_name.as_deref() == Some(method.as_str())
                        && direct_method.is_none_or(|method| candidate.method == Some(method)))
                    .ok_or_else(|| fail(RuntimeErrorKind::MissingFunction))?;
                let mut values_to_call = Vec::with_capacity(arguments.len() + 1);
                values_to_call.push(receiver_value);
                values_to_call.extend(arguments.iter().map(|argument| self.take_or_clone_value(
                    values, argument.value, argument.transfer, function.module, instruction.source,
                )).collect::<Result<Vec<_>, _>>()?);
                // Method dispatch re-enters the interpreter and can collect.
                // Keep the caller visible to the same root walk as a direct call.
                self.state.active_callers.push(ActiveCaller {
                    function,
                    frame: std::mem::take(frame),
                    result: instruction.result,
                    module: function.module,
                    source: instruction.source,
                    continuation: CallerContinuation::Synchronous,
                });
                let outcome = self.invoke_cfg_function(target, values_to_call);
                let caller = self.state.active_callers.pop()
                    .ok_or_else(|| fail(RuntimeErrorKind::InvalidControlFlow))?;
                *frame = caller.frame;
                Some(outcome?)
            }
            CfgInstructionKind::CheckedCast(value) => {
                let value = self.value(values, *value, function.module, instruction.source)?;
                let result = instruction.result.ok_or_else(|| fail(RuntimeErrorKind::InvalidControlFlow))?;
                let target = type_bindings.resolve(self.program.types(), result.ty);
                if !self.checked_cast_matches(&value, target, function.module, instruction.source)? {
                    return Err(fail(RuntimeErrorKind::InvalidValueCast));
                }
                Some(value)
            }
            CfgInstructionKind::CallableNarrow(value) => {
                let callable = self.value(values, *value, function.module, instruction.source)?;
                let Some(result) = instruction.result else {
                    return Err(fail(RuntimeErrorKind::InvalidControlFlow));
                };
                if !self.callable_matches_type(
                    &callable,
                    type_bindings.resolve(self.program.types(), result.ty),
                    function.module,
                    instruction.source,
                )? {
                    return Err(fail(RuntimeErrorKind::InvalidCallableCast));
                }
                Some(callable)
            }
            CfgInstructionKind::MakeClosure { code, captures } => Some(self.make_closure(
                *code,
                captures,
                locals,
                function.module,
                instruction.source,
            )?),
            CfgInstructionKind::MakeArray(elements) => {
                let values = elements
                    .iter()
                    .map(|value| self.value(values, *value, function.module, instruction.source))
                    .collect::<Result<Vec<_>, _>>()?;
                Some(RuntimeValue::Array(Arc::new(values)))
            }
            CfgInstructionKind::MakeObject(properties) => {
                let values = properties
                    .iter()
                    .map(|(name, value)| {
                        Ok((
                            name.clone(),
                            self.value(values, *value, function.module, instruction.source)?,
                        ))
                    })
                    .collect::<Result<Vec<_>, RuntimeError>>()?;
                Some(RuntimeValue::Object(Arc::from(values)))
            }
            CfgInstructionKind::MakeStruct {
                declaration,
                fields,
            } => {
                let resolve_field = |(name, _, value): &(String, usize, CfgValue)| {
                    Ok((
                        name.clone(),
                        self.value(values, *value, function.module, instruction.source)?,
                    ))
                };
                let canonical =
                    |(index, (_, field_index, _)): (usize, &(String, usize, CfgValue))| {
                        index == *field_index
                    };
                let fields = if fields.iter().enumerate().all(canonical) {
                    fields
                        .iter()
                        .map(resolve_field)
                        .collect::<Result<Vec<_>, _>>()?
                } else {
                    let mut ordered = fields.iter().collect::<Vec<_>>();
                    ordered.sort_unstable_by_key(|(_, field_index, _)| *field_index);
                    if !ordered.iter().copied().enumerate().all(canonical) {
                        return Err(fail(RuntimeErrorKind::InvalidStructValue));
                    }
                    ordered
                        .into_iter()
                        .map(resolve_field)
                        .collect::<Result<Vec<_>, _>>()?
                };
                let Some(result) = instruction.result else {
                    return Err(fail(RuntimeErrorKind::InvalidStructValue));
                };
                let Ok(TypeKind::Nominal {
                    declaration: result_declaration,
                    arguments,
                }) = self.program.types().get(result.ty)
                else {
                    return Err(fail(RuntimeErrorKind::InvalidStructValue));
                };
                if result_declaration != declaration {
                    return Err(fail(RuntimeErrorKind::InvalidStructValue));
                }
                Some(RuntimeValue::Struct {
                    declaration: *declaration,
                    type_arguments: if type_bindings.0.is_empty() {
                        shared_type_arguments(arguments)
                    } else {
                        Arc::from(arguments.iter().map(|ty| type_bindings.resolve(self.program.types(), *ty)).collect::<Vec<_>>())
                    },
                    fields: Arc::from(fields),
                })
            }
            CfgInstructionKind::Template(parts) => {
                let mut result = String::new();
                for part in parts {
                    match part {
                        CfgTemplatePart::Text(span) => result.push_str(
                            &crate::syntax::decode_template_text(
                                self.program
                                    .source_text(function.module, *span)
                                    .ok_or_else(|| fail(RuntimeErrorKind::InvalidControlFlow))?,
                                span.start,
                            )
                            .map_err(|_| fail(RuntimeErrorKind::InvalidControlFlow))?,
                        ),
                        CfgTemplatePart::Value(value) => {
                            let value = Self::borrow_value(
                                values,
                                *value,
                                function.module,
                                instruction.source,
                            )?;
                            result.push_str(&display_value(value));
                        }
                    }
                }
                Some(RuntimeValue::String(Arc::from(result)))
            }
            CfgInstructionKind::Index { receiver, index } => {
                let receiver =
                    Self::borrow_value(values, *receiver, function.module, instruction.source)?;
                let index =
                    Self::borrow_value(values, *index, function.module, instruction.source)?;
                Some(index_value(receiver, index).map_err(&fail)?)
            }
            CfgInstructionKind::ArrayLength(receiver) => {
                let receiver =
                    Self::borrow_value(values, *receiver, function.module, instruction.source)?;
                let RuntimeValue::Array(items) = receiver else {
                    return Err(fail(RuntimeErrorKind::InvalidOperand));
                };
                Some(RuntimeValue::Integer(items.len() as i64))
            }
            CfgInstructionKind::StructField {
                receiver,
                name,
                field_index,
            } => {
                let receiver =
                    Self::borrow_value(values, *receiver, function.module, instruction.source)?;
                let field = match receiver {
                    RuntimeValue::Struct { fields, .. } => fields
                        .get(*field_index)
                        .filter(|(field_name, _)| field_name == name)
                        .map(|(_, value)| value.clone()),
                    RuntimeValue::HttpRouteIndex(index)
                        if name == "routeCount" && *field_index == 0 =>
                    {
                        Some(RuntimeValue::Integer(
                            i64::try_from(index.route_count())
                                .map_err(|_| fail(RuntimeErrorKind::InvalidStructValue))?,
                        ))
                    }
                    _ => return Err(fail(RuntimeErrorKind::InvalidStructValue)),
                }
                .ok_or_else(|| fail(RuntimeErrorKind::MissingStructField))?;
                Some(field)
            }
            CfgInstructionKind::EnumPayload {
                value,
                declaration,
                variant_index,
                payload_index,
            } => {
                let value =
                    Self::borrow_value(values, *value, function.module, instruction.source)?;
                let RuntimeValue::Enum {
                    declaration: actual_declaration,
                    variant,
                    payload,
                } = value
                else {
                    return Err(fail(RuntimeErrorKind::InvalidEnumValue));
                };
                if actual_declaration != declaration || variant != variant_index {
                    return Err(fail(RuntimeErrorKind::InvalidEnumValue));
                }
                let expected_count = self
                    .program
                    .enum_variant_payload_count(*actual_declaration, *variant)
                    .ok_or_else(|| fail(RuntimeErrorKind::InvalidEnumValue))?;
                if payload.len() != expected_count {
                    return Err(fail(RuntimeErrorKind::InvalidEnumValue));
                }
                let payload_value = payload
                    .get(*payload_index)
                    .cloned()
                    .ok_or_else(|| fail(RuntimeErrorKind::InvalidEnumValue))?;
                let expected_type = instruction
                    .result
                    .ok_or_else(|| fail(RuntimeErrorKind::InvalidControlFlow))?
                    .ty;
                let expected_type = type_bindings.resolve(self.program.types(), expected_type);
                if !self.value_matches_type(&payload_value, expected_type) {
                    return Err(fail(RuntimeErrorKind::InvalidEnumValue));
                }
                Some(payload_value)
            }
            CfgInstructionKind::Phi(inputs) => {
                let predecessor =
                    predecessor.ok_or_else(|| fail(RuntimeErrorKind::InvalidControlFlow))?;
                let mut matching = inputs
                    .iter()
                    .filter(|input| input.predecessor == predecessor);
                let input = matching
                    .next()
                    .ok_or_else(|| fail(RuntimeErrorKind::InvalidControlFlow))?;
                if matching.next().is_some() {
                    return Err(fail(RuntimeErrorKind::InvalidControlFlow));
                }
                Some(self.value(values, input.value, function.module, instruction.source)?)
            }
            CfgInstructionKind::ResumeValue => Some(
                resume_value
                    .take()
                    .ok_or_else(|| fail(RuntimeErrorKind::InvalidControlFlow))??,
            ),
        };
        match (instruction.result, produced) {
            (Some(result), Some(value)) => {
                if !frame.values.insert(result.id, value) {
                    return Err(fail(RuntimeErrorKind::InvalidControlFlow));
                }
                Ok(())
            }
            (None, None) => Ok(()),
            _ => Err(fail(RuntimeErrorKind::InvalidControlFlow)),
        }
    }

    fn load_resolved(
        &self,
        resolved: ResolvedValue,
        module: ModuleId,
        span: Span,
    ) -> Result<RuntimeValue, RuntimeError> {
        let error = |kind| RuntimeError::at(module, span, kind);
        match resolved {
            ResolvedValue::Local(_) => Err(error(RuntimeErrorKind::InvalidControlFlow)),
            ResolvedValue::Prelude(_) => Ok(RuntimeValue::HostCallable(resolved)),
            ResolvedValue::Module(ModuleBinding::HostFunction(_)) => {
                Ok(RuntimeValue::HostCallable(resolved))
            }
            ResolvedValue::Module(ModuleBinding::Namespace(_)) => {
                Err(error(RuntimeErrorKind::UnsupportedHostValue))
            }
            ResolvedValue::Module(ModuleBinding::EnumVariant {
                declaration,
                variant_index,
            }) => match self
                .program
                .enum_variant_payload_count(declaration, variant_index)
            {
                Some(0) => Ok(RuntimeValue::Enum {
                    declaration,
                    variant: variant_index,
                    payload: Arc::from([]),
                }),
                Some(_) => Ok(RuntimeValue::EnumConstructor {
                    declaration,
                    variant: variant_index,
                }),
                None => Err(error(RuntimeErrorKind::InvalidControlFlow)),
            },
            ResolvedValue::Module(ModuleBinding::Declaration(declaration)) => {
                if self.state.function(&declaration).is_some() {
                    Ok(RuntimeValue::Function(declaration))
                } else if let Some(constant) = self
                    .program
                    .modules
                    .iter()
                    .flat_map(|module| &module.constants)
                    .find(|constant| constant.declaration == declaration)
                {
                    Ok(self.state.globals.get(&declaration).cloned()
                        .unwrap_or_else(|| constant_value(&constant.value)))
                } else {
                    let ty = self
                        .program
                        .global_type(&declaration)
                        .ok_or_else(|| error(RuntimeErrorKind::MissingGlobal))?;
                    self.state.load_global_value(self.program, declaration, ty)
                }
            }
        }
    }

    fn call_value(
        &mut self,
        callee: RuntimeValue,
        arguments: Vec<RuntimeValue>,
        module: ModuleId,
        span: Span,
        result_type: Option<TypeId>,
    ) -> Result<RuntimeValue, RuntimeError> {
        let result = match callee {
            RuntimeValue::Function(declaration) => self.invoke(declaration, arguments),
            RuntimeValue::Closure(handle) => self.invoke_closure(handle, arguments, module, span),
            RuntimeValue::HostCallable(function) => {
                let types = self.program.types();
                self.state
                    .call_host(self.host, types, function, &arguments, result_type)
                    .map_err(|message| {
                        RuntimeError::at(module, span, RuntimeErrorKind::HostFailure(message))
                    })
            }
            RuntimeValue::EnumConstructor {
                declaration,
                variant,
            } => {
                let arity = self
                    .program
                    .enum_variant_payload_count(declaration, variant)
                    .ok_or_else(|| {
                        RuntimeError::at(module, span, RuntimeErrorKind::InvalidControlFlow)
                    })?;
                if arguments.len() != arity {
                    return Err(RuntimeError::at(
                        module,
                        span,
                        RuntimeErrorKind::ArgumentCount,
                    ));
                }
                Ok(RuntimeValue::Enum {
                    declaration,
                    variant,
                    payload: Arc::from(arguments),
                })
            }
            _ => Err(RuntimeError::at(
                module,
                span,
                RuntimeErrorKind::UnsupportedHostValue,
            )),
        }?;
        if result_type.is_some_and(|expected| !self.value_matches_type(&result, expected)) {
            return Err(RuntimeError::at(
                module,
                span,
                RuntimeErrorKind::CallResultTypeMismatch,
            ));
        }
        Ok(result)
    }

    fn call_resolved_callback(
        &mut self,
        callback: &RuntimeValue,
        function: &'program TypedCfgFunction,
        span: Span,
        arguments: Vec<RuntimeValue>,
        captures: Vec<RuntimeValue>,
    ) -> Result<RuntimeValue, RuntimeError> {
        let result = match callback {
            RuntimeValue::Function(declaration) => self.invoke(*declaration, arguments),
            RuntimeValue::Closure(_) => self.invoke_resolved_closure(function, arguments, captures),
            _ => unreachable!("resolved callback must be a function or closure"),
        }?;
        if !function.asynchronous
            && function
                .result
                .is_some_and(|expected| !self.value_matches_type(&result, expected))
        {
            return Err(RuntimeError::at(
                function.module,
                span,
                RuntimeErrorKind::CallResultTypeMismatch,
            ));
        }
        Ok(result)
    }

    fn invoke_closure(
        &mut self,
        handle: HeapId,
        arguments: Vec<RuntimeValue>,
        module: ModuleId,
        span: Span,
    ) -> Result<RuntimeValue, RuntimeError> {
        let (function, captures) = self.closure_target(handle, module, span)?;
        self.invoke_resolved_closure(function, arguments, captures)
    }

    fn invoke_resolved_closure(
        &mut self,
        function: &'program TypedCfgFunction,
        arguments: Vec<RuntimeValue>,
        captures: Vec<RuntimeValue>,
    ) -> Result<RuntimeValue, RuntimeError> {
        if function.asynchronous {
            let task = self.start_async_task(function, arguments, captures)?;
            return Ok(RuntimeValue::Task(task));
        }
        if self.state.call_depth >= MAX_ACTIVATION_DEPTH {
            return Err(RuntimeError::global(RuntimeErrorKind::RecursionLimit));
        }
        self.state.call_depth += 1;
        let result = self.execute_function_with_captures(function, arguments, captures);
        self.state.call_depth -= 1;
        if self.state.call_depth == 0 {
            self.run_ready_tasks();
        }
        result
    }

    fn value(
        &self,
        values: &DenseValueSlots,
        value: CfgValue,
        module: ModuleId,
        span: Span,
    ) -> Result<RuntimeValue, RuntimeError> {
        Self::borrow_value(values, value, module, span).cloned()
    }

    fn borrow_value(
        values: &DenseValueSlots,
        value: CfgValue,
        module: ModuleId,
        span: Span,
    ) -> Result<&RuntimeValue, RuntimeError> {
        values
            .get(&value.id)
            .ok_or_else(|| RuntimeError::at(module, span, RuntimeErrorKind::MissingValue))
    }

    fn take_or_clone_value(
        &self,
        values: &mut DenseValueSlots,
        value: CfgValue,
        transfer: bool,
        module: ModuleId,
        span: Span,
    ) -> Result<RuntimeValue, RuntimeError> {
        take_or_clone_frame_value(values, value, transfer, module, span)
    }
}

#[cfg(feature = "solution-native-baseline")]
pub(crate) fn start_task_immediately_from_native<'program>(
    state: &mut ExecutionState<'program>,
    host: &mut dyn HostFunctions,
    task: TaskId,
) {
    let program = state.program;
    if state
        .tasks
        .get(task)
        .is_some_and(|record| matches!(record.continuation, Some(TaskContinuation::Interpreted(_))))
    {
        Interpreter {
            program,
            state: InterpreterState::Borrowed(state),
            host,
            debugger: None,
        }
        .advance_task(task);
        return;
    }
    let (function, activation, entry) = match state.tasks.get_mut(task) {
        Some(record) if matches!(record.state, RuntimeTaskState::Runnable) => {
            let Some(TaskContinuation::Native { activation, entry }) = record.continuation.take()
            else {
                state.settle_task(
                    task,
                    Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow)),
                );
                return;
            };
            let Some(function) = record.function else {
                state.settle_task(
                    task,
                    Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow)),
                );
                return;
            };
            record.state = RuntimeTaskState::Running;
            (function, activation, entry)
        }
        _ => return,
    };
    let Some(entry) = entry else {
        state.settle_task(
            task,
            Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow)),
        );
        return;
    };
    advance_native_task_with_owner(program, state, host, task, function, activation, entry);
}

#[cfg(feature = "solution-native-baseline")]
fn advance_native_task_with_owner<'program>(
    program: &'program TypedCfgProgram,
    state: &mut ExecutionState<'program>,
    host: &mut dyn HostFunctions,
    task: TaskId,
    function: CfgFunctionIdentity,
    activation: crate::native_baseline::NativeActivation,
    entry: crate::native_abi::VjNativeStepFn,
) {
    if state.native_inline_depth >= MAX_ACTIVATION_DEPTH {
        state.settle_task(
            task,
            Err(RuntimeError::global(RuntimeErrorKind::RecursionLimit)),
        );
        state.recycle_native_activation(activation);
        return;
    }
    state.native_inline_depth += 1;
    #[cfg(feature = "execution-diagnostics")]
    {
        state.diagnostics.native_task_advances += 1;
    }
    let task_scope = state
        .tasks
        .get(task)
        .and_then(|record| record.cancellation_scope.clone());
    let previous_scope = std::mem::replace(&mut state.active_cancellation_scope, task_scope);
    let native_roots = activation
        .runtime_value_handles(state.native_value_arena_id())
        .collect();
    state.begin_native_safepoint(native_roots);
    let mut callers = Vec::<(TaskId, CfgFunctionIdentity, Option<CancellationScope>, bool)>::new();
    let mut current = Some((task, function, activation, entry));
    while let Some((task, function, activation, entry)) = current.take() {
        match advance_native_task_inner(program, state, host, task, function, activation, entry) {
            NativeTaskAdvance::Terminal(recycle) => {
                if let Some(activation) = recycle {
                    state.recycle_native_activation(activation);
                }
                if callers.is_empty() {
                    break;
                }
                if state.end_native_safepoint().is_err() {
                    state.settle_task(
                        task,
                        Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow)),
                    );
                }
                state.native_inline_depth = state.native_inline_depth.saturating_sub(1);
                let Some((parent_task, parent_function, parent_scope, wait_for_child_result)) =
                    callers.pop()
                else {
                    break;
                };
                state.active_cancellation_scope = parent_scope;
                if wait_for_child_result
                    && !state
                        .tasks
                        .get(parent_task)
                        .is_some_and(|record| matches!(record.state, RuntimeTaskState::Runnable))
                {
                    break;
                }
                current = take_native_task_continuation(state, parent_task, parent_function);
            }
            NativeTaskAdvance::Activation {
                child,
                wait_for_child_result,
            } => {
                let parent_scope = state.active_cancellation_scope.clone();
                if wait_for_child_result {
                    if state.tasks.get(child).is_none() {
                        state.settle_task(
                            task,
                            Err(RuntimeError::global(RuntimeErrorKind::UnknownTask)),
                        );
                        break;
                    }
                    let Some(parent) = state.tasks.get_mut(task) else {
                        break;
                    };
                    parent.state = RuntimeTaskState::Waiting;
                    parent.waiting_on = Some(child);
                    state
                        .tasks
                        .get_mut(child)
                        .expect("child task was checked above")
                        .waiters
                        .push(task);
                }
                callers.push((task, function, parent_scope, wait_for_child_result));
                if state.native_inline_depth >= MAX_ACTIVATION_DEPTH {
                    state.settle_task(
                        child,
                        Err(RuntimeError::global(RuntimeErrorKind::RecursionLimit)),
                    );
                    let Some((parent_task, parent_function, parent_scope, _)) = callers.pop()
                    else {
                        break;
                    };
                    state.active_cancellation_scope = parent_scope;
                    current = take_native_task_continuation(state, parent_task, parent_function);
                    continue;
                }
                if state.tasks.get(child).is_some_and(|record| {
                    matches!(record.continuation, Some(TaskContinuation::Interpreted(_)))
                }) {
                    start_task_immediately_from_native(state, host, child);
                    let Some((parent_task, parent_function, parent_scope, wait_for_child_result)) =
                        callers.pop()
                    else {
                        break;
                    };
                    state.active_cancellation_scope = parent_scope;
                    if wait_for_child_result
                        && !state.tasks.get(parent_task).is_some_and(|record| {
                            matches!(record.state, RuntimeTaskState::Runnable)
                        })
                    {
                        break;
                    }
                    current = take_native_task_continuation(state, parent_task, parent_function);
                    continue;
                }
                let Some((child_function, child_activation, child_entry)) =
                    take_runnable_native_task(state, child)
                else {
                    let Some((parent_task, parent_function, parent_scope, _)) = callers.pop()
                    else {
                        break;
                    };
                    state.active_cancellation_scope = parent_scope;
                    current = take_native_task_continuation(state, parent_task, parent_function);
                    continue;
                };
                let child_scope = state
                    .tasks
                    .get(child)
                    .and_then(|record| record.cancellation_scope.clone());
                state.active_cancellation_scope = child_scope;
                state.begin_native_safepoint(
                    child_activation
                        .runtime_value_handles(state.native_value_arena_id())
                        .collect(),
                );
                state.native_inline_depth += 1;
                #[cfg(feature = "execution-diagnostics")]
                {
                    state.diagnostics.native_task_advances += 1;
                }
                current = Some((child, child_function, child_activation, child_entry));
            }
        }
    }
    if state.end_native_safepoint().is_err() {
        state.settle_task(
            task,
            Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow)),
        );
    }
    state.active_cancellation_scope = previous_scope;
    state.native_inline_depth -= 1;
}

#[cfg(feature = "solution-native-baseline")]
enum NativeTaskAdvance {
    Terminal(Option<crate::native_baseline::NativeActivation>),
    Activation {
        child: TaskId,
        wait_for_child_result: bool,
    },
}

#[cfg(feature = "solution-native-baseline")]
fn take_runnable_native_task(
    state: &mut ExecutionState<'_>,
    task: TaskId,
) -> Option<(
    CfgFunctionIdentity,
    crate::native_baseline::NativeActivation,
    crate::native_abi::VjNativeStepFn,
)> {
    let extracted = {
        let record = state.tasks.get_mut(task)?;
        if !matches!(record.state, RuntimeTaskState::Runnable) {
            None
        } else {
            let continuation = record.continuation.take();
            match (continuation, record.function) {
                (
                    Some(TaskContinuation::Native {
                        activation,
                        entry: Some(entry),
                    }),
                    Some(function),
                ) => {
                    record.state = RuntimeTaskState::Running;
                    Some(Ok((function, activation, entry)))
                }
                _ => Some(Err(())),
            }
        }
    };
    match extracted? {
        Ok(activation) => Some(activation),
        Err(()) => {
            state.settle_task(
                task,
                Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow)),
            );
            None
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
fn take_native_task_continuation(
    state: &mut ExecutionState<'_>,
    task: TaskId,
    function: CfgFunctionIdentity,
) -> Option<(
    TaskId,
    CfgFunctionIdentity,
    crate::native_baseline::NativeActivation,
    crate::native_abi::VjNativeStepFn,
)> {
    let extracted = {
        let record = state.tasks.get_mut(task)?;
        match record.continuation.take() {
            Some(TaskContinuation::Native {
                activation,
                entry: Some(entry),
            }) => {
                record.function = Some(function);
                record.state = RuntimeTaskState::Running;
                Some((activation, entry))
            }
            _ => None,
        }
    };
    match extracted {
        Some((activation, entry)) => Some((task, function, activation, entry)),
        None => {
            state.settle_task(
                task,
                Err(RuntimeError::global(RuntimeErrorKind::InvalidControlFlow)),
            );
            None
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
fn advance_native_task_inner<'program>(
    program: &'program TypedCfgProgram,
    state: &mut ExecutionState<'program>,
    host: &mut dyn HostFunctions,
    task: TaskId,
    function: CfgFunctionIdentity,
    mut activation: crate::native_baseline::NativeActivation,
    entry: crate::native_abi::VjNativeStepFn,
) -> NativeTaskAdvance {
    loop {
        let cancelled = state
            .active_cancellation_scope
            .as_ref()
            .is_some_and(CancellationScope::is_cancelled);
        if cancelled && !activation.route_cancellation() {
            state.settle_task(task, Err(RuntimeError::global(RuntimeErrorKind::Cancelled)));
            return NativeTaskAdvance::Terminal(Some(activation));
        }
        let Some(result_type) = state.tasks.get(task).map(|record| record.result_type) else {
            return NativeTaskAdvance::Terminal(Some(activation));
        };
        #[cfg(feature = "execution-diagnostics")]
        let native_step_started = std::time::Instant::now();
        #[cfg(feature = "execution-diagnostics")]
        let native_step_resumed = activation.is_resumed();
        #[cfg(feature = "execution-diagnostics")]
        state
            .diagnostics
            .native_task_step_stack
            .push(NativeTaskStepTimer {
                started: native_step_started,
                nested_elapsed_ns: 0,
            });
        #[cfg(feature = "execution-diagnostics")]
        let previous_native_function = state.replace_active_native_function(function);
        #[cfg(feature = "execution-diagnostics")]
        state
            .native_values
            .set_diagnostic_active_function(Some(function));
        let step = crate::native_baseline::NativeBaselineBackend::execute_task_step(
            program,
            state,
            host,
            entry,
            &mut activation,
            result_type,
            false,
        );
        #[cfg(feature = "execution-diagnostics")]
        {
            state.restore_active_native_function(previous_native_function);
            state
                .native_values
                .set_diagnostic_active_function(previous_native_function);
            let timer = state
                .diagnostics
                .native_task_step_stack
                .pop()
                .expect("native task step timer is balanced");
            let elapsed_ns = timer.started.elapsed().as_nanos();
            let exclusive_elapsed_ns = elapsed_ns.saturating_sub(timer.nested_elapsed_ns);
            if let Some(parent) = state.diagnostics.native_task_step_stack.last_mut() {
                parent.nested_elapsed_ns = parent.nested_elapsed_ns.saturating_add(elapsed_ns);
            }
            state.diagnostics.native_task_steps += 1;
            state.diagnostics.native_task_step_ns += elapsed_ns;
            if native_step_resumed {
                state.diagnostics.native_task_resume_steps += 1;
                state.diagnostics.native_task_resume_step_ns += elapsed_ns;
            } else {
                state.diagnostics.native_task_initial_steps += 1;
                state.diagnostics.native_task_initial_step_ns += elapsed_ns;
            }
            let function_time = state
                .diagnostics
                .native_task_function_times
                .entry(function)
                .or_default();
            function_time.steps += 1;
            function_time.elapsed_ns += elapsed_ns;
            function_time.exclusive_elapsed_ns += exclusive_elapsed_ns;
            if native_step_resumed {
                function_time.resume_steps += 1;
                function_time.resume_elapsed_ns += elapsed_ns;
                function_time.resume_exclusive_elapsed_ns += exclusive_elapsed_ns;
            } else {
                function_time.initial_steps += 1;
                function_time.initial_elapsed_ns += elapsed_ns;
                function_time.initial_exclusive_elapsed_ns += exclusive_elapsed_ns;
            }
        }
        match step {
            Err(error) => {
                state.settle_task(task, Err(error));
                return NativeTaskAdvance::Terminal(Some(activation));
            }
            Ok(crate::native_baseline::NativeStepOutcome::Returned {
                value,
                native_value,
            }) => {
                #[cfg(feature = "execution-diagnostics")]
                {
                    state.diagnostics.native_task_returns += 1;
                }
                let cancelled = state
                    .active_cancellation_scope
                    .as_ref()
                    .is_some_and(CancellationScope::is_cancelled);
                if cancelled {
                    state.settle_task(task, Err(RuntimeError::global(RuntimeErrorKind::Cancelled)));
                } else {
                    state.settle_task_with_native_value(task, Ok(value), Some(native_value));
                }
                return NativeTaskAdvance::Terminal(Some(activation));
            }
            Ok(crate::native_baseline::NativeStepOutcome::Activation(child)) => {
                let Some(record) = state.tasks.get_mut(task) else {
                    return NativeTaskAdvance::Terminal(Some(activation));
                };
                record.function = Some(function);
                record.continuation = Some(TaskContinuation::Native {
                    activation,
                    entry: Some(entry),
                });
                return NativeTaskAdvance::Activation {
                    child,
                    wait_for_child_result: false,
                };
            }
            Ok(crate::native_baseline::NativeStepOutcome::CallActivation(child)) => {
                let Some(record) = state.tasks.get_mut(task) else {
                    return NativeTaskAdvance::Terminal(Some(activation));
                };
                record.function = Some(function);
                record.continuation = Some(TaskContinuation::Native {
                    activation,
                    entry: Some(entry),
                });
                return NativeTaskAdvance::Activation {
                    child,
                    wait_for_child_result: true,
                };
            }
            Ok(crate::native_baseline::NativeStepOutcome::Pending {
                dependency,
                result_type: awaited_result_type,
            }) => {
                if would_create_wait_cycle(state, task, dependency) {
                    state.settle_task(
                        task,
                        Err(RuntimeError::global(RuntimeErrorKind::CyclicAwait)),
                    );
                    return NativeTaskAdvance::Terminal(Some(activation));
                }
                let dependency_state = match state.tasks.get(dependency) {
                    Some(record) if record.result_type == awaited_result_type => {
                        record.state.clone()
                    }
                    Some(_) => {
                        state.settle_task(
                            task,
                            Err(RuntimeError::global(
                                RuntimeErrorKind::TaskResultTypeMismatch,
                            )),
                        );
                        return NativeTaskAdvance::Terminal(Some(activation));
                    }
                    None => {
                        state.settle_task(
                            task,
                            Err(RuntimeError::global(RuntimeErrorKind::UnknownTask)),
                        );
                        return NativeTaskAdvance::Terminal(Some(activation));
                    }
                };
                match dependency_state {
                    RuntimeTaskState::Fulfilled(value) => {
                        #[cfg(feature = "execution-diagnostics")]
                        {
                            state.diagnostics.native_task_inline_resumes += 1;
                        }
                        let native_roots = activation
                            .runtime_value_handles(state.native_value_arena_id())
                            .collect();
                        state.begin_native_safepoint(native_roots);
                        let encoded = state.sweep_native_values_if_due().and_then(|()| {
                            crate::native_baseline::encode_native_resume_value(
                                state,
                                value,
                                awaited_result_type,
                                program,
                                "native-awaited-task-resume",
                            )
                        });
                        let root_scope = state.end_native_safepoint();
                        activation.set_encoded_resume_outcome(root_scope.and(encoded));
                    }
                    #[cfg(feature = "solution-native-baseline")]
                    RuntimeTaskState::FulfilledNative(value) => {
                        #[cfg(feature = "execution-diagnostics")]
                        {
                            state.diagnostics.native_task_inline_resumes += 1;
                        }
                        let native_roots = activation
                            .runtime_value_handles(state.native_value_arena_id())
                            .collect();
                        state.begin_native_safepoint(native_roots);
                        let encoded = state
                            .sweep_native_values_if_due_with_roots(&[value])
                            .map(|()| value);
                        let root_scope = state.end_native_safepoint();
                        activation.set_encoded_resume_outcome(root_scope.and(encoded));
                    }
                    RuntimeTaskState::Failed(error) => {
                        #[cfg(feature = "execution-diagnostics")]
                        {
                            state.diagnostics.native_task_inline_resumes += 1;
                        }
                        activation.set_resume_outcome(Err(error));
                    }
                    RuntimeTaskState::Pending
                    | RuntimeTaskState::Runnable
                    | RuntimeTaskState::Running
                    | RuntimeTaskState::Waiting => {
                        #[cfg(feature = "execution-diagnostics")]
                        {
                            state.diagnostics.native_task_suspensions += 1;
                        }
                        let Some(record) = state.tasks.get_mut(task) else {
                            return NativeTaskAdvance::Terminal(Some(activation));
                        };
                        record.function = Some(function);
                        record.continuation = Some(TaskContinuation::Native {
                            activation,
                            entry: Some(entry),
                        });
                        record.waiting_on = Some(dependency);
                        record.state = RuntimeTaskState::Waiting;
                        if let Some(dependency_record) = state.tasks.get_mut(dependency) {
                            dependency_record.waiters.push(task);
                        } else {
                            state.settle_task(
                                task,
                                Err(RuntimeError::global(RuntimeErrorKind::UnknownTask)),
                            );
                        }
                        return NativeTaskAdvance::Terminal(None);
                    }
                }
            }
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
fn would_create_wait_cycle(state: &ExecutionState<'_>, waiter: TaskId, dependency: TaskId) -> bool {
    let mut current = Some(dependency);
    while let Some(task) = current {
        if task == waiter {
            return true;
        }
        current = state.tasks.get(task).and_then(|record| record.waiting_on);
    }
    false
}

fn take_or_clone_frame_value(
    values: &mut DenseValueSlots,
    value: CfgValue,
    transfer: bool,
    module: ModuleId,
    span: Span,
) -> Result<RuntimeValue, RuntimeError> {
    if transfer {
        values
            .remove(&value.id)
            .ok_or_else(|| RuntimeError::at(module, span, RuntimeErrorKind::MissingValue))
    } else {
        values
            .get(&value.id)
            .cloned()
            .ok_or_else(|| RuntimeError::at(module, span, RuntimeErrorKind::MissingValue))
    }
}

fn callable_signature_matches(
    types: &TypeStore,
    expected: TypeId,
    function: &TypedCfgFunction,
) -> bool {
    let Ok(TypeKind::Function { parameters, result }) = types.get(expected) else {
        return false;
    };
    let result_matches = if function.asynchronous {
        matches!(types.get(*result), Ok(TypeKind::Task(inner)) if function.result == Some(*inner))
    } else {
        function.result == Some(*result)
    };
    parameters.len() == function.parameters.len()
        && parameters
            .iter()
            .zip(&function.parameters)
            .all(|(expected, actual)| *expected == actual.ty)
        && result_matches
}

fn runtime_value_matches_type(
    types: &TypeStore,
    tasks: &TaskArena,
    value: &RuntimeValue,
    expected: TypeId,
) -> bool {
    match types.get(expected) {
        Ok(TypeKind::Builtin(BuiltinType::Any)) => true,
        Ok(TypeKind::Builtin(BuiltinType::Void | BuiltinType::Null)) => matches!(value, RuntimeValue::Null),
        Ok(TypeKind::Builtin(BuiltinType::Bool)) => matches!(value, RuntimeValue::Boolean(_)),
        Ok(TypeKind::Builtin(BuiltinType::Int)) => matches!(value, RuntimeValue::Integer(_)),
        Ok(TypeKind::Builtin(BuiltinType::Float)) => matches!(value, RuntimeValue::Float(_)),
        Ok(TypeKind::Builtin(BuiltinType::String)) => matches!(value, RuntimeValue::String(_)),
        Ok(TypeKind::Builtin(BuiltinType::Bytes)) => matches!(value, RuntimeValue::Bytes(_)),
        Ok(TypeKind::Builtin(BuiltinType::Object)) => matches!(value, RuntimeValue::Object(_)),
        Ok(TypeKind::Array(element)) => match value {
            RuntimeValue::Array(values) => values
                .iter()
                .all(|value| runtime_value_matches_type(types, tasks, value, *element)),
            _ => false,
        },
        Ok(TypeKind::Optional(inner)) => {
            matches!(value, RuntimeValue::Null)
                || runtime_value_matches_type(types, tasks, value, *inner)
        }
        Ok(TypeKind::Task(result)) => match value {
            RuntimeValue::Task(task) => tasks
                .get(*task)
                .is_some_and(|record| record.result_type == *result),
            _ => false,
        },
        Ok(TypeKind::Union(variants)) => variants
            .iter()
            .any(|variant| runtime_value_matches_type(types, tasks, value, *variant)),
        Ok(TypeKind::Nominal {
            declaration,
            arguments,
        }) => match value {
            RuntimeValue::Enum {
                declaration: value_declaration,
                ..
            } => value_declaration == declaration,
            RuntimeValue::Struct {
                declaration: value_declaration,
                type_arguments,
                ..
            } => value_declaration == declaration && type_arguments.as_ref() == arguments,
            RuntimeValue::HttpRouteIndex(index) => {
                index.declaration() == *declaration
                    && index.is_owned_by(tasks.id)
                    && arguments.is_empty()
            }
            _ => false,
        },
        Ok(TypeKind::Function { .. }) => {
            matches!(
                value,
                RuntimeValue::Function(_)
                    | RuntimeValue::Closure(_)
                    | RuntimeValue::HostCallable(_)
            )
        }
        Ok(TypeKind::Pointer(_) | TypeKind::Variable(_) | TypeKind::Interface(_)) | Err(_) => false,
    }
}

fn materialize_host_value(
    types: &TypeStore,
    tasks: &TaskArena,
    value: &HostValue,
    expected: TypeId,
) -> Option<RuntimeValue> {
    let kind = types.get(expected).ok()?;
    match (value, kind) {
        (HostValue::Null, TypeKind::Builtin(BuiltinType::Void | BuiltinType::Any | BuiltinType::Null))
        | (HostValue::Null, TypeKind::Optional(_)) => Some(RuntimeValue::Null),
        (HostValue::Boolean(value), TypeKind::Builtin(BuiltinType::Bool | BuiltinType::Any)) => {
            Some(RuntimeValue::Boolean(*value))
        }
        (HostValue::Integer(value), TypeKind::Builtin(BuiltinType::Int | BuiltinType::Any)) => {
            Some(RuntimeValue::Integer(*value))
        }
        (HostValue::Float(value), TypeKind::Builtin(BuiltinType::Float | BuiltinType::Any)) => {
            Some(RuntimeValue::Float(*value))
        }
        (HostValue::String(value), TypeKind::Builtin(BuiltinType::String | BuiltinType::Any)) => {
            Some(RuntimeValue::String(value.clone()))
        }
        (HostValue::Bytes(value), TypeKind::Builtin(BuiltinType::Bytes | BuiltinType::Any)) => {
            Some(RuntimeValue::Bytes(value.clone()))
        }
        (HostValue::Object(fields), TypeKind::Builtin(BuiltinType::Object | BuiltinType::Any)) => {
            let values = fields
                .iter()
                .map(|(name, value)| {
                    Some((
                        name.clone(),
                        materialize_host_value(types, tasks, value, any_type(types)?)?,
                    ))
                })
                .collect::<Option<Vec<_>>>()?;
            Some(RuntimeValue::Object(Arc::from(values)))
        }
        (HostValue::Array(values), TypeKind::Builtin(BuiltinType::Any)) => {
            let element = any_type(types)?;
            let values = values
                .iter()
                .map(|value| materialize_host_value(types, tasks, value, element))
                .collect::<Option<Vec<_>>>()?;
            Some(RuntimeValue::Array(Arc::new(values)))
        }
        (HostValue::Array(values), TypeKind::Array(element)) => {
            let values = values
                .iter()
                .map(|value| materialize_host_value(types, tasks, value, *element))
                .collect::<Option<Vec<_>>>()?;
            Some(RuntimeValue::Array(Arc::new(values)))
        }
        (value, TypeKind::Optional(inner)) => materialize_host_value(types, tasks, value, *inner),
        (value, TypeKind::Union(variants)) => variants
            .iter()
            .find_map(|variant| materialize_host_value(types, tasks, value, *variant)),
        (HostValue::Struct { nominal, fields }, TypeKind::Builtin(BuiltinType::Any)) => {
            let type_id = types.external_nominal_type_id(nominal)?;
            materialize_host_struct(types, tasks, nominal, fields, type_id)
        }
        (
            HostValue::Struct { nominal, fields },
            TypeKind::Nominal {
                declaration,
                arguments,
            },
        ) => {
            let type_id = types.external_nominal_type_id(nominal)?;
            match types.get(type_id).ok()? {
                TypeKind::Nominal {
                    declaration: actual,
                    arguments: actual_arguments,
                } if actual == declaration && actual_arguments == arguments => {
                    materialize_host_struct(types, tasks, nominal, fields, type_id)
                }
                _ => None,
            }
        }
        (
            HostValue::Enum {
                nominal,
                variant,
                payload,
            },
            TypeKind::Builtin(BuiltinType::Any),
        ) => {
            let type_id = types.external_nominal_type_id(nominal)?;
            materialize_host_enum(types, tasks, nominal, variant, payload, type_id)
        }
        (
            HostValue::Enum {
                nominal,
                variant,
                payload,
            },
            TypeKind::Nominal {
                declaration,
                arguments,
            },
        ) => {
            let type_id = types.external_nominal_type_id(nominal)?;
            match types.get(type_id).ok()? {
                TypeKind::Nominal {
                    declaration: actual,
                    arguments: actual_arguments,
                } if actual == declaration && actual_arguments == arguments => {
                    materialize_host_enum(types, tasks, nominal, variant, payload, type_id)
                }
                _ => None,
            }
        }
        _ => None,
    }
}

fn any_type(types: &TypeStore) -> Option<TypeId> {
    types.builtin(BuiltinType::Any)
}

fn materialize_host_struct(
    types: &TypeStore,
    tasks: &TaskArena,
    nominal: &ExternalNominalType,
    values: &[(String, HostValue)],
    type_id: TypeId,
) -> Option<RuntimeValue> {
    let (declaration, arguments) = match types.get(type_id).ok()? {
        TypeKind::Nominal {
            declaration,
            arguments,
        } => (*declaration, arguments),
        _ => return None,
    };
    let fields = match types.external_nominal_layout(nominal)? {
        ExternalNominalLayout::Struct(fields) => fields,
        _ => return None,
    };
    if fields.len() != values.len() {
        return None;
    }
    let mut result = Vec::with_capacity(fields.len());
    for field in fields {
        let mut matches = values.iter().filter(|(name, _)| name == &field.name);
        let (_, value) = matches.next()?;
        if matches.next().is_some() {
            return None;
        }
        result.push((
            field.name.clone(),
            materialize_host_value(types, tasks, value, field.ty)?,
        ));
    }
    Some(RuntimeValue::Struct {
        declaration,
        type_arguments: shared_type_arguments(arguments),
        fields: Arc::from(result),
    })
}

fn materialize_host_enum(
    types: &TypeStore,
    tasks: &TaskArena,
    nominal: &ExternalNominalType,
    name: &str,
    values: &[HostValue],
    type_id: TypeId,
) -> Option<RuntimeValue> {
    let declaration = match types.get(type_id).ok()? {
        TypeKind::Nominal { declaration, .. } => *declaration,
        _ => return None,
    };
    let variants = match types.external_nominal_layout(nominal)? {
        ExternalNominalLayout::Enum(variants) => variants,
        _ => return None,
    };
    let (index, variant) = variants
        .iter()
        .enumerate()
        .find(|(_, variant)| variant.name == name)?;
    if variant.payload.len() != values.len() {
        return None;
    }
    let payload = values
        .iter()
        .zip(&variant.payload)
        .map(|(value, ty)| materialize_host_value(types, tasks, value, *ty))
        .collect::<Option<Vec<_>>>()?;
    Some(RuntimeValue::Enum {
        declaration,
        variant: index,
        payload: Arc::from(payload),
    })
}

fn enqueue_runtime_root(root: RuntimeRoot<'_>, pending: &mut Vec<RuntimeGraphWork>) {
    match root {
        RuntimeRoot::Value(value) => collect_runtime_references(value, pending),
        RuntimeRoot::Task(task) => pending.push(RuntimeGraphWork::Task(task)),
        RuntimeRoot::Heap(handle) => pending.push(RuntimeGraphWork::Heap(handle)),
        #[cfg(feature = "solution-native-baseline")]
        RuntimeRoot::NativeValue(value) => pending.push(RuntimeGraphWork::NativeValue(value)),
    }
}

fn collect_runtime_references(value: &RuntimeValue, pending: &mut Vec<RuntimeGraphWork>) {
    match value {
        RuntimeValue::Task(task) => pending.push(RuntimeGraphWork::Task(*task)),
        RuntimeValue::Closure(handle) | RuntimeValue::Cell(handle) => {
            pending.push(RuntimeGraphWork::Heap(*handle))
        }
        RuntimeValue::Array(values) => {
            for value in values.iter() {
                collect_runtime_references(value, pending);
            }
        }
        RuntimeValue::Enum {
            payload: values, ..
        } => {
            for value in values.iter() {
                collect_runtime_references(value, pending);
            }
        }
        RuntimeValue::Object(properties) => {
            for (_, value) in properties.iter() {
                collect_runtime_references(value, pending);
            }
        }
        RuntimeValue::Struct { fields, .. } => {
            for (_, value) in fields.iter() {
                collect_runtime_references(value, pending);
            }
        }
        RuntimeValue::Null
        | RuntimeValue::Undefined
        | RuntimeValue::Boolean(_)
        | RuntimeValue::Integer(_)
        | RuntimeValue::Float(_)
        | RuntimeValue::String(_)
        | RuntimeValue::Bytes(_)
        | RuntimeValue::EnumConstructor { .. }
        | RuntimeValue::HttpRouteIndex(_)
        | RuntimeValue::Function(_)
        | RuntimeValue::HostCallable(_) => {}
    }
}

fn heap_error(error: HeapError) -> RuntimeError {
    RuntimeError::global(match error {
        HeapError::ArenaIdExhausted | HeapError::SlotIdExhausted => {
            RuntimeErrorKind::HeapHandleExhausted
        }
        HeapError::ForeignOrStaleHandle | HeapError::InvalidMarkSet => {
            RuntimeErrorKind::InvalidHeapHandle
        }
    })
}

fn retain_external_closure(
    heap: &ManagedHeap<RuntimeHeapObject>,
    roots: &mut HashMap<HeapId, usize>,
    closure: &RuntimeValue,
) -> Result<(), RuntimeError> {
    let RuntimeValue::Closure(handle) = closure else {
        return Err(RuntimeError::global(RuntimeErrorKind::UnsupportedHostValue));
    };
    if !matches!(
        heap.get(*handle).map_err(heap_error)?,
        RuntimeHeapObject::Closure { .. }
    ) {
        return Err(RuntimeError::global(RuntimeErrorKind::InvalidHeapHandle));
    }
    let count = roots.entry(*handle).or_default();
    *count = count
        .checked_add(1)
        .ok_or_else(|| RuntimeError::global(RuntimeErrorKind::ClosureRootCountOverflow))?;
    Ok(())
}

fn release_external_closure(
    roots: &mut HashMap<HeapId, usize>,
    closure: &RuntimeValue,
) -> Result<(), RuntimeError> {
    let RuntimeValue::Closure(handle) = closure else {
        return Err(RuntimeError::global(RuntimeErrorKind::UnsupportedHostValue));
    };
    let Some(count) = roots.get_mut(handle) else {
        return Err(RuntimeError::global(
            RuntimeErrorKind::ClosureNotExternallyRooted,
        ));
    };
    *count -= 1;
    if *count == 0 {
        roots.remove(handle);
    }
    Ok(())
}

fn visit_frame_roots(frame: &ExecutionFrame, visitor: &mut impl FnMut(RuntimeRoot<'_>)) {
    for value in frame.locals.values().chain(frame.values.values()) {
        visitor(RuntimeRoot::Value(value));
    }
    let resumed = match &frame.resume_value {
        Some(Ok(value)) => Some(value),
        Some(Err(error)) => error.thrown_value(),
        None => None,
    };
    if let Some(value) = resumed {
        visitor(RuntimeRoot::Value(value));
    }
    if let Some(value) = frame.pending_exception.as_ref().and_then(RuntimeError::thrown_value) {
        visitor(RuntimeRoot::Value(value));
    }
}

pub struct NoHostFunctions;

impl HostFunctions for NoHostFunctions {
    fn call(
        &mut self,
        _function: ResolvedValue,
        _arguments: &[RuntimeValue],
        _tasks: &mut HostCallContext<'_>,
    ) -> Result<RuntimeValue, String> {
        Err("no host implementation is registered".to_owned())
    }
}

fn constant_value(value: &ConstantValue) -> RuntimeValue {
    match value {
        ConstantValue::Bool(value) => RuntimeValue::Boolean(*value),
        ConstantValue::Int(value) => RuntimeValue::Integer(*value),
        ConstantValue::Float(bits) => RuntimeValue::Float(f64::from_bits(*bits)),
        ConstantValue::String(value) => RuntimeValue::String(Arc::from(value.as_str())),
        ConstantValue::Array(values) => RuntimeValue::Array(Arc::new(values.iter().map(constant_value).collect())),
    }
}

pub(crate) fn parse_integer(text: &str) -> Option<i64> {
    let text = text.replace('_', "");
    let (sign, unsigned) = match text.strip_prefix('-') {
        Some(remaining) => (-1_i8, remaining),
        None => (1_i8, text.as_str()),
    };
    let (digits, radix) = if let Some(digits) = unsigned.strip_prefix("0x") {
        (digits, 16)
    } else if let Some(digits) = unsigned.strip_prefix("0X") {
        (digits, 16)
    } else if let Some(digits) = unsigned.strip_prefix("0b") {
        (digits, 2)
    } else if let Some(digits) = unsigned.strip_prefix("0B") {
        (digits, 2)
    } else if let Some(digits) = unsigned.strip_prefix("0o") {
        (digits, 8)
    } else if let Some(digits) = unsigned.strip_prefix("0O") {
        (digits, 8)
    } else {
        (unsigned, 10)
    };
    let magnitude = u64::from_str_radix(digits, radix).ok()?;
    if sign < 0 {
        (0_u64.wrapping_sub(magnitude) as i64).into()
    } else {
        i64::try_from(magnitude).ok()
    }
}

pub(crate) fn unary(operator: &str, value: &RuntimeValue) -> Result<RuntimeValue, RuntimeErrorKind> {
    match (operator, value) {
        ("!", RuntimeValue::Boolean(value)) => Ok(RuntimeValue::Boolean(!value)),
        ("+", RuntimeValue::Integer(value)) => Ok(RuntimeValue::Integer(*value)),
        ("+", RuntimeValue::Float(value)) => Ok(RuntimeValue::Float(*value)),
        ("-", RuntimeValue::Integer(value)) => Ok(RuntimeValue::Integer(value.wrapping_neg())),
        ("-", RuntimeValue::Float(value)) => Ok(RuntimeValue::Float(-value)),
        ("~", RuntimeValue::Integer(value)) => Ok(RuntimeValue::Integer(!value)),
        _ => Err(RuntimeErrorKind::InvalidOperand),
    }
}

pub(crate) fn binary(
    operator: &str,
    left: &RuntimeValue,
    right: &RuntimeValue,
) -> Result<RuntimeValue, RuntimeErrorKind> {
    match (operator, left, right) {
        ("+", RuntimeValue::Integer(left), RuntimeValue::Integer(right)) => {
            Ok(RuntimeValue::Integer(left.wrapping_add(*right)))
        }
        ("-", RuntimeValue::Integer(left), RuntimeValue::Integer(right)) => {
            Ok(RuntimeValue::Integer(left.wrapping_sub(*right)))
        }
        ("*", RuntimeValue::Integer(left), RuntimeValue::Integer(right)) => {
            Ok(RuntimeValue::Integer(left.wrapping_mul(*right)))
        }
        ("/", RuntimeValue::Integer(_), RuntimeValue::Integer(0))
        | ("%", RuntimeValue::Integer(_), RuntimeValue::Integer(0)) => {
            Err(RuntimeErrorKind::DivisionByZero)
        }
        ("/", RuntimeValue::Integer(left), RuntimeValue::Integer(right)) => {
            Ok(RuntimeValue::Integer(left.wrapping_div(*right)))
        }
        ("%", RuntimeValue::Integer(left), RuntimeValue::Integer(right)) => {
            Ok(RuntimeValue::Integer(left.wrapping_rem(*right)))
        }
        ("**", RuntimeValue::Integer(base), RuntimeValue::Integer(exponent))
            if (0..=u32::MAX as i64).contains(exponent) =>
        {
            Ok(RuntimeValue::Integer(base.wrapping_pow(*exponent as u32)))
        }
        ("**", RuntimeValue::Integer(_), RuntimeValue::Integer(_)) => {
            Err(RuntimeErrorKind::InvalidExponent)
        }
        ("+", RuntimeValue::Float(left), RuntimeValue::Float(right)) => {
            Ok(RuntimeValue::Float(left + right))
        }
        ("-", RuntimeValue::Float(left), RuntimeValue::Float(right)) => {
            Ok(RuntimeValue::Float(left - right))
        }
        ("*", RuntimeValue::Float(left), RuntimeValue::Float(right)) => {
            Ok(RuntimeValue::Float(left * right))
        }
        ("/", RuntimeValue::Float(left), RuntimeValue::Float(right)) => {
            Ok(RuntimeValue::Float(left / right))
        }
        ("%", RuntimeValue::Float(left), RuntimeValue::Float(right)) => {
            Ok(RuntimeValue::Float(left % right))
        }
        ("**", RuntimeValue::Float(left), RuntimeValue::Float(right)) => {
            Ok(RuntimeValue::Float(left.powf(*right)))
        }
        ("+", RuntimeValue::String(left), RuntimeValue::String(right)) => {
            let mut result = String::with_capacity(left.len() + right.len());
            result.push_str(left);
            result.push_str(right);
            Ok(RuntimeValue::String(Arc::from(result)))
        }
        ("==", left, right) => Ok(RuntimeValue::Boolean(left == right)),
        ("!=", left, right) => Ok(RuntimeValue::Boolean(left != right)),
        ("<", RuntimeValue::Integer(left), RuntimeValue::Integer(right)) => {
            Ok(RuntimeValue::Boolean(left < right))
        }
        (">", RuntimeValue::Integer(left), RuntimeValue::Integer(right)) => {
            Ok(RuntimeValue::Boolean(left > right))
        }
        ("<=", RuntimeValue::Integer(left), RuntimeValue::Integer(right)) => {
            Ok(RuntimeValue::Boolean(left <= right))
        }
        (">=", RuntimeValue::Integer(left), RuntimeValue::Integer(right)) => {
            Ok(RuntimeValue::Boolean(left >= right))
        }
        ("<", RuntimeValue::Float(left), RuntimeValue::Float(right)) => {
            Ok(RuntimeValue::Boolean(left < right))
        }
        (">", RuntimeValue::Float(left), RuntimeValue::Float(right)) => {
            Ok(RuntimeValue::Boolean(left > right))
        }
        ("<=", RuntimeValue::Float(left), RuntimeValue::Float(right)) => {
            Ok(RuntimeValue::Boolean(left <= right))
        }
        (">=", RuntimeValue::Float(left), RuntimeValue::Float(right)) => {
            Ok(RuntimeValue::Boolean(left >= right))
        }
        ("<", RuntimeValue::String(left), RuntimeValue::String(right)) => {
            Ok(RuntimeValue::Boolean(left < right))
        }
        (">", RuntimeValue::String(left), RuntimeValue::String(right)) => {
            Ok(RuntimeValue::Boolean(left > right))
        }
        ("<=", RuntimeValue::String(left), RuntimeValue::String(right)) => {
            Ok(RuntimeValue::Boolean(left <= right))
        }
        (">=", RuntimeValue::String(left), RuntimeValue::String(right)) => {
            Ok(RuntimeValue::Boolean(left >= right))
        }
        ("&&" | "||", _, _) | ("===" | "!==", _, _) => Err(RuntimeErrorKind::InvalidOperand),
        _ => Err(RuntimeErrorKind::InvalidOperand),
    }
}

fn index_value(
    receiver: &RuntimeValue,
    index: &RuntimeValue,
) -> Result<RuntimeValue, RuntimeErrorKind> {
    let RuntimeValue::Array(values) = receiver else {
        return Err(RuntimeErrorKind::InvalidOperand);
    };
    let RuntimeValue::Integer(index) = index else {
        return Err(RuntimeErrorKind::InvalidOperand);
    };
    let index = usize::try_from(*index).map_err(|_| RuntimeErrorKind::InvalidIndex)?;
    values
        .get(index)
        .cloned()
        .ok_or(RuntimeErrorKind::InvalidIndex)
}

pub(crate) fn display_value(value: &RuntimeValue) -> String {
    match value {
        RuntimeValue::Null => "null".to_owned(),
        RuntimeValue::Undefined => "undefined".to_owned(),
        RuntimeValue::Boolean(value) => value.to_string(),
        RuntimeValue::Integer(value) => value.to_string(),
        RuntimeValue::Float(value) => value.to_string(),
        RuntimeValue::String(value) => value.to_string(),
        RuntimeValue::Bytes(value) => format!("[bytes {}]", value.len()),
        RuntimeValue::Array(values) => values
            .iter()
            .map(display_value)
            .collect::<Vec<_>>()
            .join(","),
        RuntimeValue::Object(_) => "[object Object]".to_owned(),
        RuntimeValue::Struct { .. } => "[object Object]".to_owned(),
        RuntimeValue::HttpRouteIndex(_) => "[object Object]".to_owned(),
        RuntimeValue::Enum { .. } => "[enum]".to_owned(),
        RuntimeValue::EnumConstructor { .. } => "[function]".to_owned(),
        RuntimeValue::Function(_) | RuntimeValue::Closure(_) | RuntimeValue::HostCallable(_) => {
            "[function]".to_owned()
        }
        RuntimeValue::Cell(_) => "[internal cell]".to_owned(),
        RuntimeValue::Task(_) => "[task]".to_owned(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::checked_program::CheckedProgram;
    use crate::module_graph::CompilationSession;
    use crate::resolver::PackageResolver;
    use crate::semantic::PreludeSymbols;
    use crate::source_parser::VjSourceParser;
    use std::fs;
    use std::path::PathBuf;
    use std::sync::atomic::{AtomicU64, Ordering};

    static NEXT_TEMP_ID: AtomicU64 = AtomicU64::new(0);

    #[test]
    fn task_marking_validates_generation_before_existing_mark() {
        crate::isolate_test!(
            task_marking_validates_generation_before_existing_mark,
            __isolated_body_task_marking_validates_generation_before_existing_mark
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_task_marking_validates_generation_before_existing_mark() {
        let mut types = TypeStore::new().unwrap();
        let result_type = types.intern(TypeKind::Builtin(BuiltinType::Int)).unwrap();
        let mut tasks = TaskArena::new().unwrap();
        let make_task = || RuntimeTask {
            function: None,
            result_type,
            continuation: None,
            state: RuntimeTaskState::Fulfilled(RuntimeValue::Integer(1)),
            waiting_on: None,
            waiters: Vec::new(),
            cancellation_scope: None,
        };
        let stale = tasks.insert(make_task());
        assert!(tasks.release(stale));
        let live = tasks.insert(make_task());
        assert_eq!(live.slot, stale.slot);
        assert_ne!(live.generation, stale.generation);

        let mut marks = vec![0; tasks.slots.len()];
        assert!(
            tasks
                .mark_for_collection(live, &mut marks)
                .unwrap()
                .is_some()
        );
        assert_eq!(marks[live.slot], 1);
        assert!(
            tasks
                .mark_for_collection(live, &mut marks)
                .unwrap()
                .is_none()
        );
        assert!(matches!(
            tasks.mark_for_collection(stale, &mut marks),
            Err(error) if error.kind == RuntimeErrorKind::UnknownTask
        ));
        assert_eq!(marks[live.slot], 1);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_type_fact_tables_keep_arena_identity() {
        crate::isolate_test!(
            native_type_fact_tables_keep_arena_identity,
            __isolated_body_native_type_fact_tables_keep_arena_identity
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_type_fact_tables_keep_arena_identity() {
        let tree = TempTree::new();
        let session = tree.checked("func main() -> int { return 1; }\n");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let int = cfg.types().builtin(BuiltinType::Int).unwrap();
        let mut foreign_types = TypeStore::new().unwrap();
        let foreign_int = foreign_types
            .intern(TypeKind::Builtin(BuiltinType::Int))
            .unwrap();
        assert_eq!(int.index(), foreign_int.index());

        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let mut tags = vec![None; cfg.types().len()];
        tags[int.index() as usize] = Some(crate::native_abi::VJ_VALUE_INT);
        let mut array_kinds = vec![None; cfg.types().len()];
        array_kinds[int.index() as usize] = Some(crate::native_baseline::NativeArrayKinds {
            int: true,
            string: false,
            function: false,
            structure: false,
            generic: false,
        });
        interpreter
            .state
            .set_native_type_facts(cfg.types().arena_id(), tags, array_kinds);

        assert_eq!(
            interpreter.state.native_type_tag(int),
            Some(crate::native_abi::VJ_VALUE_INT)
        );
        assert_eq!(interpreter.state.native_array_kinds(int).unwrap().int, true);
        assert_eq!(interpreter.state.native_type_tag(foreign_int), None);
        assert_eq!(interpreter.state.native_array_kinds(foreign_int), None);
    }

    #[test]
    fn http_route_index_value_is_bound_to_its_task_arena() {
        crate::isolate_test!(
            http_route_index_value_is_bound_to_its_task_arena,
            __isolated_body_http_route_index_value_is_bound_to_its_task_arena
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_http_route_index_value_is_bound_to_its_task_arena() {
        let owner = TaskArena::new().unwrap();
        let foreign = TaskArena::new().unwrap();
        let index = HttpRouteIndexValue::new(
            DeclarationId {
                module: ModuleId::from_index(0),
                item_index: 0,
            },
            owner.id,
            crate::http_route_index::HttpRouteIndex::default(),
        );

        assert!(index.is_owned_by(owner.id));
        assert!(!index.is_owned_by(foreign.id));
    }

    #[test]
    fn host_struct_construction_checks_layout_and_canonicalizes_field_order() {
        crate::isolate_test!(
            host_struct_construction_checks_layout_and_canonicalizes_field_order,
            __isolated_body_host_struct_construction_checks_layout_and_canonicalizes_field_order
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_host_struct_construction_checks_layout_and_canonicalizes_field_order() {
        let mut types = TypeStore::new().unwrap();
        let int = types.intern(TypeKind::Builtin(BuiltinType::Int)).unwrap();
        let string = types
            .intern(TypeKind::Builtin(BuiltinType::String))
            .unwrap();
        let declaration = DeclarationId {
            module: ModuleId::from_index(0),
            item_index: 0,
        };
        let nominal = types
            .intern(TypeKind::Nominal {
                declaration,
                arguments: Vec::new(),
            })
            .unwrap();
        let key = ExternalNominalType {
            module: "std.http".to_owned(),
            name: "Request".to_owned(),
        };
        types
            .bind_external_nominal(
                key.clone(),
                nominal,
                ExternalNominalLayout::Struct(vec![
                    crate::types::ExternalStructFieldLayout {
                        name: "method".to_owned(),
                        ty: string,
                    },
                    crate::types::ExternalStructFieldLayout {
                        name: "status".to_owned(),
                        ty: int,
                    },
                ]),
            )
            .unwrap();
        let mut tasks = TaskArena::new().unwrap();
        let heap = ManagedHeap::new().unwrap();
        let mut closure_roots = HashMap::new();
        let mut callbacks = HashMap::new();
        let context = HostCallContext {
            program: None,
            tasks: &mut tasks,
            types: &types,
            heap: &heap,
            closure_roots: &mut closure_roots,
            callbacks: &mut callbacks,
            callback_queues: None,
            created: Vec::new(),
            cancellation_scope: None,
            call_result_type: None,
        };
        let value = context
            .external_struct_value(
                &key,
                &[
                    ("status".to_owned(), RuntimeValue::Integer(200)),
                    ("method".to_owned(), RuntimeValue::String(Arc::from("GET"))),
                ],
            )
            .unwrap();
        let RuntimeValue::Struct { fields, .. } = value else {
            panic!("host constructor must produce a nominal struct");
        };
        assert_eq!(fields[0].0, "method");
        assert_eq!(fields[1].0, "status");
        assert!(
            context
                .external_struct_value(
                    &key,
                    &[
                        ("method".to_owned(), RuntimeValue::Integer(3)),
                        ("status".to_owned(), RuntimeValue::Integer(200)),
                    ],
                )
                .is_err()
        );
        let dto = HostValue::Struct {
            nominal: key.clone(),
            fields: vec![
                ("status".to_owned(), HostValue::Integer(202)),
                ("method".to_owned(), HostValue::String(Arc::from("POST"))),
            ],
        };
        let materialized = materialize_host_value(&types, context.tasks, &dto, nominal).unwrap();
        let RuntimeValue::Struct { fields, .. } = materialized else {
            panic!("host DTO must become a nominal runtime struct on the owner");
        };
        assert_eq!(fields[0].0, "method");
        assert_eq!(fields[1].0, "status");
        assert!(
            materialize_host_value(
                &types,
                context.tasks,
                &HostValue::Struct {
                    nominal: key,
                    fields: vec![
                        ("method".to_owned(), HostValue::Integer(1)),
                        ("status".to_owned(), HostValue::Integer(202)),
                    ],
                },
                nominal,
            )
            .is_none()
        );
    }

    #[test]
    fn host_events_are_sendable_without_runtime_values() {
        crate::isolate_test!(
            host_events_are_sendable_without_runtime_values,
            __isolated_body_host_events_are_sendable_without_runtime_values
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_host_events_are_sendable_without_runtime_values() {
        fn assert_send<T: Send>() {}
        assert_send::<HostEvent>();
        assert_send::<HostEventPoll>();
    }

    struct TempTree(PathBuf);

    impl TempTree {
        fn checked(&self, source: &str) -> CompilationSession {
            let entry = self.0.join("main.vj");
            fs::write(&entry, source).unwrap();
            fs::write(self.0.join("vj.json"), r#"{"manifestVersion":1,"name":"fixture","version":"1.0.0","entry":"main","exports":{".":"main"}}"#).unwrap();
            fs::create_dir_all(self.0.join("stdlib")).unwrap();
            fs::write(self.0.join("stdlib/json.vj"), "").unwrap();
            let resolver =
                PackageResolver::load(entry.clone(), self.0.join("stdlib"), Vec::new()).unwrap();
            CompilationSession::load(&entry, &VjSourceParser, &resolver).unwrap()
        }

        fn new() -> Self {
            let id = NEXT_TEMP_ID.fetch_add(1, Ordering::Relaxed);
            let path = std::env::temp_dir()
                .join(format!("vj-engine-execution-{}-{id}", std::process::id()));
            fs::create_dir_all(&path).unwrap();
            Self(path)
        }
    }

    fn awaited_result_type(cfg: &TypedCfgProgram, function: &TypedCfgFunction) -> TypeId {
        let task_type = function.parameters[0].ty;
        match cfg.types().get(task_type).unwrap() {
            TypeKind::Task(result) => *result,
            other => panic!("expected a task type, got {other:?}"),
        }
    }

    impl Drop for TempTree {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }

    #[test]
    fn executes_checked_module_initialization_calls_branches_and_integer_rules() {
        crate::isolate_test!(
            executes_checked_module_initialization_calls_branches_and_integer_rules,
            __isolated_body_executes_checked_module_initialization_calls_branches_and_integer_rules
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_executes_checked_module_initialization_calls_branches_and_integer_rules() {
        let tree = TempTree::new();
        let session = tree.checked(
            "const seed: int = 40;\nvar answer: int = seed + 2;\nfunc add(left: int, right: int) -> int { return left + right; }\nfunc choose(flag: bool) -> int { if (flag) { return add(answer, 0); } else { return 0; } }\nfunc main() -> int { return choose(true); }\nfunc wrapping() -> int { return 9223372036854775807 + 1; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let functions = &cfg.modules[0].functions;
        let main = functions
            .iter()
            .find(|function| function.declaration.unwrap().item_index == 4)
            .unwrap()
            .declaration
            .unwrap();
        let wrapping = functions
            .iter()
            .find(|function| function.declaration.unwrap().item_index == 5)
            .unwrap()
            .declaration
            .unwrap();

        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        assert_eq!(
            interpreter.run_entry(main, Vec::new()).unwrap(),
            RuntimeValue::Integer(42)
        );
        assert_eq!(
            interpreter.invoke(wrapping, Vec::new()).unwrap(),
            RuntimeValue::Integer(i64::MIN)
        );
        assert_eq!(
            interpreter.global(DeclarationId {
                module: cfg.modules[0].module,
                item_index: 1,
            }),
            Some(&RuntimeValue::Integer(42))
        );
    }

    #[test]
    fn constructs_nominal_structs_and_reads_fields_by_declaration_identity() {
        crate::isolate_test!(
            constructs_nominal_structs_and_reads_fields_by_declaration_identity,
            __isolated_body_constructs_nominal_structs_and_reads_fields_by_declaration_identity
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_constructs_nominal_structs_and_reads_fields_by_declaration_identity() {
        let tree = TempTree::new();
        let session = tree.checked(
            "struct Pair { left: int, right: int }\nstruct Box { pair: Pair }\nfunc main() -> int { let pair: Pair = Pair { right: 20, left: 22 }; mut changed = pair; changed.left += 1; changed.right = 21; mut boxed = Box { pair: changed }; boxed.pair.left = 40; return pair.left + pair.right + changed.left + changed.right + boxed.pair.left + boxed.pair.right; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let entry = cfg.modules[0].functions[0].declaration.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        assert_eq!(
            interpreter.run_entry(entry, Vec::new()).unwrap(),
            RuntimeValue::Integer(147)
        );
    }

    #[test]
    fn generic_struct_fields_use_the_expected_instantiation_types() {
        crate::isolate_test!(
            generic_struct_fields_use_the_expected_instantiation_types,
            __isolated_body_generic_struct_fields_use_the_expected_instantiation_types
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_generic_struct_fields_use_the_expected_instantiation_types() {
        let tree = TempTree::new();
        let session = tree.checked(
            "struct Box<T> { value: T }\nfunc readInteger(boxed: Box<int>) -> int { return boxed.value; }\nfunc useString(boxed: Box<string>) -> int { return 0; }\nfunc main() -> int { let boxed: Box<int> = Box { value: 42 }; return readInteger(boxed); }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let int_box_type = cfg.modules[0].functions[0].parameters[0].ty;
        let string_box_type = cfg.modules[0].functions[1].parameters[0].ty;
        let TypeKind::Nominal {
            declaration,
            arguments: int_arguments,
        } = cfg.types().get(int_box_type).unwrap()
        else {
            panic!("Box<int> parameter must keep its nominal type");
        };
        let TypeKind::Nominal {
            arguments: string_arguments,
            ..
        } = cfg.types().get(string_box_type).unwrap()
        else {
            panic!("Box<string> parameter must keep its nominal type");
        };
        let wrong_generic_value = RuntimeValue::Struct {
            declaration: *declaration,
            type_arguments: Arc::from(string_arguments.clone()),
            fields: Arc::from([(
                "value".to_owned(),
                RuntimeValue::String(Arc::from("not an int")),
            )]),
        };
        let entry = cfg.modules[0].functions[2].declaration.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        assert!(!interpreter.value_matches_type(&wrong_generic_value, int_box_type));
        assert_eq!(int_arguments.len(), 1);

        assert_eq!(
            interpreter.run_entry(entry, Vec::new()).unwrap(),
            RuntimeValue::Integer(42)
        );
    }

    #[test]
    fn synchronous_calls_use_the_activation_stack_and_preserve_return_destinations() {
        crate::isolate_test!(synchronous_calls_use_the_activation_stack_and_preserve_return_destinations, __isolated_body_synchronous_calls_use_the_activation_stack_and_preserve_return_destinations);
    }

    #[allow(dead_code)]
    fn __isolated_body_synchronous_calls_use_the_activation_stack_and_preserve_return_destinations()
    {
        let tree = TempTree::new();
        let session = tree.checked(
            "func descend(n: int) -> int { if (n == 0) { return 0; } return descend(n - 1) + 1; }\nfunc main() -> int { return descend(500); }\nfunc safe() -> int { return 1; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let declaration = |item_index| {
            cfg.modules[0]
                .functions
                .iter()
                .find(|function| function.declaration.unwrap().item_index == item_index)
                .unwrap()
                .declaration
                .unwrap()
        };
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        assert_eq!(
            interpreter.invoke(declaration(1), Vec::new()).unwrap(),
            RuntimeValue::Integer(500)
        );
        assert!(interpreter.state.active_callers.is_empty());
        assert_eq!(interpreter.state.call_depth, 0);

        let overflow = tree.checked(
            "func descend(n: int) -> int { if (n == 0) { return 0; } return descend(n - 1) + 1; }\nfunc main() -> int { return descend(600); }\nfunc safe() -> int { return 1; }\n",
        );
        let checked = CheckedProgram::check(&overflow, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let declaration = |item_index| {
            cfg.modules[0]
                .functions
                .iter()
                .find(|function| function.declaration.unwrap().item_index == item_index)
                .unwrap()
                .declaration
                .unwrap()
        };
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        assert_eq!(
            interpreter
                .invoke(declaration(1), Vec::new())
                .unwrap_err()
                .kind,
            RuntimeErrorKind::RecursionLimit
        );
        assert!(interpreter.state.active_callers.is_empty());
        assert_eq!(interpreter.state.call_depth, 0);
        assert_eq!(
            interpreter.invoke(declaration(2), Vec::new()).unwrap(),
            RuntimeValue::Integer(1)
        );
    }

    #[test]
    fn synchronous_caller_frame_survives_hot_async_call() {
        crate::isolate_test!(
            synchronous_caller_frame_survives_hot_async_call,
            __isolated_body_synchronous_caller_frame_survives_hot_async_call
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_synchronous_caller_frame_survives_hot_async_call() {
        let tree = TempTree::new();
        let session = tree.checked(
            "async func touch(value: int) -> int { return value + 1; }\nfunc main() -> int { let saved: int = 17; let task: Task<int> = touch(saved); return saved; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let main = cfg.modules[0]
            .functions
            .iter()
            .find(|function| function.declaration.unwrap().item_index == 1)
            .unwrap()
            .declaration
            .unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        assert_eq!(
            interpreter.run_entry(main, Vec::new()).unwrap(),
            RuntimeValue::Integer(17)
        );
        assert!(interpreter.state.active_callers.is_empty());
        assert_eq!(interpreter.state.call_depth, 0);
    }

    #[test]
    fn nested_hot_async_calls_use_the_iterative_dispatcher() {
        crate::isolate_test!(
            nested_hot_async_calls_use_the_iterative_dispatcher,
            __isolated_body_nested_hot_async_calls_use_the_iterative_dispatcher
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_nested_hot_async_calls_use_the_iterative_dispatcher() {
        let tree = TempTree::new();
        let session = tree.checked(
            "async func child(task: Task<int>) -> int { return await task; }\nasync func parent(task: Task<int>) -> int { return await child(task); }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let functions = &cfg.modules[0].functions;
        let child = functions[0].declaration.unwrap();
        let parent = functions[1].declaration.unwrap();
        let result_type = awaited_result_type(&cfg, &functions[0]);
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let pending = interpreter.create_pending_task(result_type).unwrap();

        let RuntimeValue::Task(parent_task) = interpreter
            .invoke(parent, vec![RuntimeValue::Task(pending)])
            .unwrap()
        else {
            panic!("async parent returns a task handle");
        };

        assert_eq!(interpreter.state.tasks.slots.len(), 3);
        let parent_record = interpreter.state.tasks.get(parent_task).unwrap();
        assert_eq!(
            parent_record.function,
            Some(CfgFunctionIdentity::Declaration(parent))
        );
        let child_task = parent_record
            .waiting_on
            .expect("parent waits on child task");
        assert!(matches!(parent_record.state, RuntimeTaskState::Waiting));
        let child_record = interpreter.state.tasks.get(child_task).unwrap();
        assert_eq!(
            child_record.function,
            Some(CfgFunctionIdentity::Declaration(child))
        );
        assert_eq!(child_record.waiting_on, Some(pending));
        assert!(matches!(child_record.state, RuntimeTaskState::Waiting));

        interpreter
            .settle_task(pending, Ok(RuntimeValue::Integer(42)))
            .unwrap();
        assert_eq!(
            interpreter.task_result(parent_task),
            Some(Ok(RuntimeValue::Integer(42)))
        );
        assert_eq!(interpreter.state.tasks.slots.len(), 3);
    }

    #[test]
    fn non_tail_await_keeps_the_child_task_and_parent_continuation() {
        crate::isolate_test!(
            non_tail_await_keeps_the_child_task_and_parent_continuation,
            __isolated_body_non_tail_await_keeps_the_child_task_and_parent_continuation
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_non_tail_await_keeps_the_child_task_and_parent_continuation() {
        let tree = TempTree::new();
        let session = tree.checked(
            "async func child(task: Task<int>) -> int { return await task; }\nasync func parent(task: Task<int>) -> int { let value: int = await child(task); return value + 1; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let functions = &cfg.modules[0].functions;
        let child = functions[0].declaration.unwrap();
        let parent = functions[1].declaration.unwrap();
        let result_type = awaited_result_type(&cfg, &functions[0]);
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let pending = interpreter.create_pending_task(result_type).unwrap();

        let RuntimeValue::Task(parent_task) = interpreter
            .invoke(parent, vec![RuntimeValue::Task(pending)])
            .unwrap()
        else {
            panic!("async parent returns a task handle");
        };

        assert_eq!(interpreter.state.tasks.slots.len(), 3);
        let parent_record = interpreter.state.tasks.get(parent_task).unwrap();
        assert_eq!(
            parent_record.function,
            Some(CfgFunctionIdentity::Declaration(parent))
        );
        let child_task = parent_record
            .waiting_on
            .expect("parent waits on child task");
        assert!(matches!(parent_record.state, RuntimeTaskState::Waiting));
        assert_eq!(
            interpreter.state.tasks.get(child_task).unwrap().function,
            Some(CfgFunctionIdentity::Declaration(child))
        );

        interpreter
            .settle_task(pending, Ok(RuntimeValue::Integer(42)))
            .unwrap();
        assert_eq!(
            interpreter.task_result(parent_task),
            Some(Ok(RuntimeValue::Integer(43)))
        );
        assert_eq!(interpreter.state.tasks.slots.len(), 3);
    }

    #[test]
    fn executes_arrays_templates_and_preserves_function_errors() {
        crate::isolate_test!(
            executes_arrays_templates_and_preserves_function_errors,
            __isolated_body_executes_arrays_templates_and_preserves_function_errors
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_executes_arrays_templates_and_preserves_function_errors() {
        let tree = TempTree::new();
        let session = tree.checked(
            "func first(values: [int]) -> int { return values[1]; }\nfunc greet(name: string) -> string { return `hello ${name}`; }\nfunc divide(left: int, right: int) -> int { return left / right; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let functions = &cfg.modules[0].functions;
        let declaration = |item_index| {
            functions
                .iter()
                .find(|function| function.declaration.unwrap().item_index == item_index)
                .unwrap()
                .declaration
                .unwrap()
        };
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        assert_eq!(
            interpreter
                .invoke(
                    declaration(0),
                    vec![RuntimeValue::Array(Arc::new(vec![
                        RuntimeValue::Integer(3),
                        RuntimeValue::Integer(9),
                    ]))],
                )
                .unwrap(),
            RuntimeValue::Integer(9)
        );
        assert_eq!(
            interpreter
                .invoke(declaration(1), vec![RuntimeValue::String(Arc::from("VJ"))],)
                .unwrap(),
            RuntimeValue::String(Arc::from("hello VJ"))
        );
        assert_eq!(
            interpreter
                .invoke(
                    declaration(2),
                    vec![RuntimeValue::Integer(4), RuntimeValue::Integer(0)],
                )
                .unwrap_err()
                .kind,
            RuntimeErrorKind::DivisionByZero
        );
    }

    #[cfg(feature = "solution-tiered-jit")]
    #[test]
    fn tiered_backend_compiles_repeated_pure_integer_calls_after_interpreting_them() {
        crate::isolate_test!(tiered_backend_compiles_repeated_pure_integer_calls_after_interpreting_them, __isolated_body_tiered_backend_compiles_repeated_pure_integer_calls_after_interpreting_them);
    }

    #[cfg(feature = "solution-tiered-jit")]
    #[allow(dead_code)]
    fn __isolated_body_tiered_backend_compiles_repeated_pure_integer_calls_after_interpreting_them()
    {
        let tree = TempTree::new();
        let session = tree.checked(
            "func bump(value: int) -> int { return value + 1; } func main() -> int { let mut index: int = 0; let mut total: int = 0; while (index < 40) { total = total + bump(41); index = index + 1; } return total; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let entry = cfg.modules[0].functions[1].declaration.unwrap();
        let bump = cfg.modules[0].functions[0].declaration.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        assert_eq!(
            interpreter.run_entry(entry, Vec::new()).unwrap(),
            RuntimeValue::Integer(1680)
        );
        assert!(interpreter.tiered_code.contains_key(&bump));
    }

    #[cfg(feature = "solution-tiered-jit")]
    #[test]
    fn tiered_native_code_is_guarded_by_profiled_arguments_and_preserves_wrapping_integer_semantics()
     {
        crate::isolate_test!(tiered_native_code_is_guarded_by_profiled_arguments_and_preserves_wrapping_integer_semantics, __isolated_body_tiered_native_code_is_guarded_by_profiled_arguments_and_preserves_wrapping_integer_semantics);
    }

    #[cfg(feature = "solution-tiered-jit")]
    #[allow(dead_code)]
    fn __isolated_body_tiered_native_code_is_guarded_by_profiled_arguments_and_preserves_wrapping_integer_semantics()
     {
        let tree = TempTree::new();
        let session = tree.checked(
            "func add(left: int, right: int) -> int { return left + right; } func main() -> int { let mut index: int = 0; let mut total: int = 0; while (index < 20) { total = total + add(41, 1); index = index + 1; } return add(9223372036854775807, 1); }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let entry = cfg.modules[0].functions[1].declaration.unwrap();
        let add = cfg.modules[0].functions[0].declaration.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        assert_eq!(
            interpreter.run_entry(entry, Vec::new()).unwrap(),
            RuntimeValue::Integer(i64::MIN)
        );
        assert!(interpreter.tiered_code.contains_key(&add));
    }

    #[test]
    fn array_for_in_preserves_order_break_continue_and_empty_exit() {
        crate::isolate_test!(
            array_for_in_preserves_order_break_continue_and_empty_exit,
            __isolated_body_array_for_in_preserves_order_break_continue_and_empty_exit
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_array_for_in_preserves_order_break_continue_and_empty_exit() {
        let tree = TempTree::new();
        let session = tree.checked(
            "func sum(values: [int]) -> int { let mut total: int = 0; for value in values { if (value == 2) { continue; } if (value == 5) { break; } total = total + value; } return total; } func first(values: [[int]]) -> int { let mut total: int = 0; for group in values { for value in group { total = total + value; break; } } return total; } func main() -> int { return sum([1, 2, 3, 5, 9]) + first([[1, 2], [3]]); }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let entry = cfg.modules[0].functions[2].declaration.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        assert_eq!(
            interpreter.run_entry(entry, Vec::new()).unwrap(),
            RuntimeValue::Integer(8)
        );
    }

    #[test]
    fn array_for_in_keeps_iteration_state_across_awaits() {
        crate::isolate_test!(
            array_for_in_keeps_iteration_state_across_awaits,
            __isolated_body_array_for_in_keeps_iteration_state_across_awaits
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_array_for_in_keeps_iteration_state_across_awaits() {
        let tree = TempTree::new();
        let session = tree.checked(
            "async func sum(values: [Task<int>]) -> int { let mut total: int = 0; for pending in values { total = total + await pending; } return total; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let function = &cfg.modules[0].functions[0];
        let result_type = function.result.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let first = interpreter.create_pending_task(result_type).unwrap();
        let second = interpreter.create_pending_task(result_type).unwrap();
        let RuntimeValue::Task(sum_task) = interpreter
            .invoke(
                function.declaration.unwrap(),
                vec![RuntimeValue::Array(Arc::new(vec![
                    RuntimeValue::Task(first),
                    RuntimeValue::Task(second),
                ]))],
            )
            .unwrap()
        else {
            panic!("async function returns a task");
        };
        assert_eq!(interpreter.task_result(sum_task), None);
        interpreter
            .settle_task(first, Ok(RuntimeValue::Integer(11)))
            .unwrap();
        assert_eq!(interpreter.task_result(sum_task), None);
        interpreter
            .settle_task(second, Ok(RuntimeValue::Integer(31)))
            .unwrap();
        assert_eq!(
            interpreter.task_result(sum_task),
            Some(Ok(RuntimeValue::Integer(42)))
        );
    }

    #[test]
    fn pending_await_resumes_the_async_task() {
        crate::isolate_test!(
            pending_await_resumes_the_async_task,
            __isolated_body_pending_await_resumes_the_async_task
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_pending_await_resumes_the_async_task() {
        let tree = TempTree::new();
        let session = tree.checked(
            "async func waitFor(task: Task<int>) -> int { return await task; }\nasync func immediate(value: int) -> int { return value + 1; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let function = cfg.modules[0]
            .functions
            .iter()
            .find(|function| function.declaration.unwrap().item_index == 0)
            .unwrap();
        let declaration = function.declaration.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let pending = interpreter
            .create_pending_task(awaited_result_type(&cfg, function))
            .unwrap();
        let RuntimeValue::Task(task) = interpreter
            .invoke(declaration, vec![RuntimeValue::Task(pending)])
            .unwrap()
        else {
            panic!("async calls return task handles");
        };
        assert_eq!(interpreter.task_result(task), None);
        assert_eq!(
            interpreter
                .settle_task(pending, Ok(RuntimeValue::Float(8.0)))
                .unwrap_err()
                .kind,
            RuntimeErrorKind::TaskResultTypeMismatch
        );
        assert!(
            interpreter
                .settle_task(pending, Ok(RuntimeValue::Integer(8)))
                .unwrap()
        );
        assert_eq!(
            interpreter.task_result(task),
            Some(Ok(RuntimeValue::Integer(8)))
        );
        let immediate = cfg.modules[0]
            .functions
            .iter()
            .find(|function| function.declaration.unwrap().item_index == 1)
            .unwrap()
            .declaration
            .unwrap();
        let RuntimeValue::Task(immediate_task) = interpreter
            .invoke(immediate, vec![RuntimeValue::Integer(4)])
            .unwrap()
        else {
            panic!("async calls return task handles");
        };
        assert_eq!(
            interpreter.task_result(immediate_task),
            Some(Ok(RuntimeValue::Integer(5)))
        );
    }

    #[test]
    fn completion_wakes_tasks_waiting_on_other_vj_tasks() {
        crate::isolate_test!(
            completion_wakes_tasks_waiting_on_other_vj_tasks,
            __isolated_body_completion_wakes_tasks_waiting_on_other_vj_tasks
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_completion_wakes_tasks_waiting_on_other_vj_tasks() {
        let tree = TempTree::new();
        let session = tree.checked(
            "async func relay(task: Task<int>) -> int { return await task; }\nasync func plusOne(task: Task<int>) -> int { return (await task) + 1; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let relay = cfg.modules[0].functions[0].declaration.unwrap();
        let plus_one = cfg.modules[0].functions[1].declaration.unwrap();
        let result_type = awaited_result_type(&cfg, &cfg.modules[0].functions[0]);
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let external = interpreter.create_pending_task(result_type).unwrap();
        let RuntimeValue::Task(inner) = interpreter
            .invoke(relay, vec![RuntimeValue::Task(external)])
            .unwrap()
        else {
            panic!("async calls return task handles");
        };
        let RuntimeValue::Task(outer) = interpreter
            .invoke(plus_one, vec![RuntimeValue::Task(inner)])
            .unwrap()
        else {
            panic!("async calls return task handles");
        };
        assert_eq!(interpreter.task_result(outer), None);
        interpreter
            .settle_task(external, Ok(RuntimeValue::Integer(40)))
            .unwrap();
        assert_eq!(
            interpreter.task_result(inner),
            Some(Ok(RuntimeValue::Integer(40)))
        );
        assert_eq!(
            interpreter.task_result(outer),
            Some(Ok(RuntimeValue::Integer(41)))
        );
    }

    #[test]
    fn safepoint_collection_reclaims_only_unreachable_terminal_tasks() {
        crate::isolate_test!(
            safepoint_collection_reclaims_only_unreachable_terminal_tasks,
            __isolated_body_safepoint_collection_reclaims_only_unreachable_terminal_tasks
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_safepoint_collection_reclaims_only_unreachable_terminal_tasks() {
        let tree = TempTree::new();
        let session =
            tree.checked("async func waitFor(task: Task<int>) -> int { return await task; }\n");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let function = &cfg.modules[0].functions[0];
        let declaration = function.declaration.unwrap();
        let result_type = awaited_result_type(&cfg, function);
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let external = interpreter.create_pending_task(result_type).unwrap();
        let RuntimeValue::Task(waiter) = interpreter
            .invoke(declaration, vec![RuntimeValue::Task(external)])
            .unwrap()
        else {
            panic!("async invocation returns a task handle");
        };

        assert_eq!(interpreter.collect_unreachable_tasks().unwrap(), 0);
        assert!(
            interpreter
                .settle_task(external, Ok(RuntimeValue::Integer(41)))
                .unwrap()
        );
        interpreter.retain_task(waiter).unwrap();
        assert_eq!(
            interpreter.collect_unreachable_tasks().unwrap(),
            1,
            "the now-unreferenced dependency result is reclaimable"
        );
        assert_eq!(
            interpreter.task_result(waiter),
            Some(Ok(RuntimeValue::Integer(41)))
        );
        interpreter.release_task(waiter).unwrap();
        assert_eq!(interpreter.collect_unreachable_tasks().unwrap(), 1);
        assert_eq!(interpreter.task_result(waiter), None);

        let replacement = interpreter.create_pending_task(result_type).unwrap();
        assert_ne!(replacement, waiter);
        assert_eq!(
            interpreter
                .settle_task(waiter, Ok(RuntimeValue::Integer(9)))
                .unwrap_err()
                .kind,
            RuntimeErrorKind::UnknownTask,
            "a stale handle must not alias a task reusing its slot"
        );

        let nested = interpreter.create_pending_task(result_type).unwrap();
        assert!(
            interpreter
                .settle_task(nested, Ok(RuntimeValue::Integer(7)))
                .unwrap()
        );
        interpreter.state.globals.insert(
            declaration,
            RuntimeValue::Object(Arc::from([(
                "items".to_owned(),
                RuntimeValue::Array(Arc::new(vec![RuntimeValue::Task(nested)])),
            )])),
        );
        assert_eq!(
            interpreter.collect_unreachable_tasks().unwrap(),
            0,
            "nested task values in globals are strong roots"
        );
        interpreter.state.globals.remove(&declaration);
        assert_eq!(interpreter.collect_unreachable_tasks().unwrap(), 1);

        let host_owned = interpreter.create_pending_task(result_type).unwrap();
        assert!(
            interpreter
                .settle_task(host_owned, Ok(RuntimeValue::Integer(12)))
                .unwrap()
        );
        interpreter.retain_task(host_owned).unwrap();
        interpreter.retain_task(host_owned).unwrap();
        assert_eq!(interpreter.collect_unreachable_tasks().unwrap(), 0);
        assert_eq!(
            interpreter.task_result(host_owned),
            Some(Ok(RuntimeValue::Integer(12))),
            "a delayed host completion handle remains live when supplied as an embedder root"
        );
        interpreter.release_task(host_owned).unwrap();
        assert_eq!(interpreter.collect_unreachable_tasks().unwrap(), 0);
        interpreter.release_task(host_owned).unwrap();
        assert_eq!(interpreter.collect_unreachable_tasks().unwrap(), 1);
        assert_eq!(interpreter.task_result(host_owned), None);
        assert_eq!(
            interpreter.release_task(host_owned).unwrap_err().kind,
            RuntimeErrorKind::TaskNotExternallyRooted
        );

        let closed = interpreter.create_pending_task(result_type).unwrap();
        assert!(
            interpreter
                .settle_task(closed, Ok(RuntimeValue::Integer(13)))
                .unwrap()
        );
        let alias = closed;
        assert!(interpreter.state.tasks.close_terminal(closed));
        assert!(
            interpreter.state.tasks.close_terminal(alias),
            "close is idempotent for aliases"
        );
        assert_eq!(
            interpreter.task_result(alias),
            Some(Ok(RuntimeValue::Integer(13))),
            "closing one alias must not destroy the terminal result"
        );
        interpreter
            .state
            .globals
            .insert(declaration, RuntimeValue::Task(alias));
        assert_eq!(interpreter.collect_unreachable_tasks().unwrap(), 0);
        interpreter.state.globals.remove(&declaration);
        assert_eq!(interpreter.collect_unreachable_tasks().unwrap(), 1);
        assert_eq!(interpreter.task_result(alias), None);
    }

    #[test]
    fn task_allocation_pressure_collects_at_a_runtime_safepoint() {
        crate::isolate_test!(
            task_allocation_pressure_collects_at_a_runtime_safepoint,
            __isolated_body_task_allocation_pressure_collects_at_a_runtime_safepoint
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_task_allocation_pressure_collects_at_a_runtime_safepoint() {
        let tree = TempTree::new();
        let session = tree.checked("func main() -> int { return 0; }\n");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let result_type = cfg.modules[0].functions[0].result.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let retained = interpreter.create_pending_task(result_type).unwrap();
        interpreter.retain_task(retained).unwrap();
        interpreter
            .settle_task(retained, Ok(RuntimeValue::Integer(1)))
            .unwrap();

        for _ in 1..TASK_COLLECTION_ALLOCATION_INTERVAL {
            let task = interpreter.create_pending_task(result_type).unwrap();
            interpreter.retain_task(task).unwrap();
            interpreter
                .settle_task(task, Ok(RuntimeValue::Integer(2)))
                .unwrap();
            interpreter.release_task(task).unwrap();
        }

        assert!(interpreter.state.tasks.collection_due());
        assert!(
            interpreter
                .maybe_collect_runtime_at_safepoint(None, 0)
                .unwrap()
        );
        assert_eq!(
            interpreter.task_result(retained),
            Some(Ok(RuntimeValue::Integer(1))),
            "an externally rooted terminal task must survive allocation-pressure collection"
        );
        assert!(!interpreter.state.tasks.collection_due());
        assert_eq!(
            interpreter.state.tasks.ids().count(),
            1,
            "unreachable terminal tasks must not accumulate in the arena"
        );
        interpreter.release_task(retained).unwrap();
        assert_eq!(interpreter.collect_unreachable_tasks().unwrap(), 1);
    }

    #[test]
    fn task_collection_budget_scales_with_retained_live_tasks() {
        crate::isolate_test!(
            task_collection_budget_scales_with_retained_live_tasks,
            __isolated_body_task_collection_budget_scales_with_retained_live_tasks
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_task_collection_budget_scales_with_retained_live_tasks() {
        let mut tasks = TaskArena::new().unwrap();
        tasks.live_count = 8_192;
        tasks.reset_collection_budget();

        assert_eq!(tasks.next_collection_allocation_threshold, 2_048);
        tasks.allocations_since_collection = 2_047;
        assert!(!tasks.collection_due());
        tasks.allocations_since_collection += 1;
        assert!(tasks.collection_due());
    }

    #[test]
    fn runtime_root_visitor_covers_active_frames_globals_and_task_continuations() {
        crate::isolate_test!(runtime_root_visitor_covers_active_frames_globals_and_task_continuations, __isolated_body_runtime_root_visitor_covers_active_frames_globals_and_task_continuations);
    }

    #[allow(dead_code)]
    fn __isolated_body_runtime_root_visitor_covers_active_frames_globals_and_task_continuations() {
        let tree = TempTree::new();
        let session =
            tree.checked("async func waitFor(task: Task<int>) -> int { return await task; }\n");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let function = &cfg.modules[0].functions[0];
        let declaration = function.declaration.unwrap();
        let result_type = awaited_result_type(&cfg, function);
        let task_handle_type = function.parameters[0].ty;
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        interpreter
            .state
            .globals
            .insert(declaration, RuntimeValue::String(Arc::from("global-root")));
        interpreter.state.active_callers.push(ActiveCaller {
            function,
            frame: ExecutionFrame {
                locals: {
                    let mut locals = DenseLocalSlots::with_len(function.local_count);
                    let slot = function
                        .slot_for_binding(function.parameters[0].binding)
                        .unwrap();
                    assert!(
                        locals.insert(slot, RuntimeValue::String(Arc::from("parked-caller-root")),)
                    );
                    locals
                },
                ..ExecutionFrame::default()
            },
            result: None,
            module: function.module,
            source: UNKNOWN_SPAN,
            continuation: CallerContinuation::Synchronous,
        });
        let waiting = interpreter.create_pending_task(result_type).unwrap();
        let waiting_frame = ExecutionFrame {
            values: [(
                CfgValueId(1),
                RuntimeValue::String(Arc::from("task-continuation-root")),
            )]
            .into(),
            ..ExecutionFrame::default()
        };
        let waiting_record = interpreter.state.tasks.get_mut(waiting).unwrap();
        waiting_record.state = RuntimeTaskState::Waiting;
        waiting_record.continuation = Some(TaskContinuation::Interpreted(waiting_frame));
        let completed = interpreter.create_pending_task(task_handle_type).unwrap();
        assert!(
            interpreter
                .settle_task(completed, Ok(RuntimeValue::Task(waiting)))
                .unwrap()
        );
        let mut current = ExecutionFrame {
            values: [
                (
                    CfgValueId(0),
                    RuntimeValue::String(Arc::from("current-frame-root")),
                ),
                (
                    CfgValueId(2),
                    RuntimeValue::Array(Arc::new(vec![RuntimeValue::Task(completed)])),
                ),
            ]
            .into(),
            ..ExecutionFrame::default()
        };

        let mut values = Vec::new();
        let mut tasks = Vec::new();
        let mut has_current_task_root = false;
        interpreter
            .visit_runtime_roots(Some(&current), &mut |root| match root {
                RuntimeRoot::Value(RuntimeValue::String(value)) => values.push(value.to_string()),
                RuntimeRoot::Value(RuntimeValue::Array(items)) => {
                    has_current_task_root = items.contains(&RuntimeValue::Task(completed));
                }
                RuntimeRoot::Value(_) => {}
                RuntimeRoot::Task(task) => tasks.push(task),
                RuntimeRoot::Heap(_) => {}
                #[cfg(feature = "solution-native-baseline")]
                RuntimeRoot::NativeValue(_) => {}
            })
            .unwrap();
        assert!(values.contains(&"global-root".to_owned()));
        assert!(values.contains(&"current-frame-root".to_owned()));
        assert!(values.contains(&"parked-caller-root".to_owned()));
        assert!(has_current_task_root);
        assert!(tasks.contains(&waiting), "waiting tasks are direct roots");

        let mut task_values = Vec::new();
        interpreter
            .visit_task_roots(waiting, &mut |root| {
                if let RuntimeRoot::Value(RuntimeValue::String(value)) = root {
                    task_values.push(value.to_string());
                }
            })
            .unwrap();
        assert_eq!(task_values, ["task-continuation-root"]);

        assert_eq!(
            interpreter
                .collect_unreachable_tasks_with_current_frame(Some(&current))
                .unwrap(),
            0,
            "a task nested in the active frame retains its result graph"
        );
        current.values.remove(&CfgValueId(2));
        assert_eq!(
            interpreter
                .collect_unreachable_tasks_with_current_frame(Some(&current))
                .unwrap(),
            1
        );
        assert_eq!(interpreter.task_result(completed), None);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_entry_result_is_settled_by_the_shared_task_owner() {
        crate::isolate_test!(
            native_async_entry_result_is_settled_by_the_shared_task_owner,
            __isolated_body_native_async_entry_result_is_settled_by_the_shared_task_owner
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_entry_result_is_settled_by_the_shared_task_owner() {
        let tree = TempTree::new();
        let session = tree.checked("async func main() -> int { return 42; }\n");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let result_type = cfg.modules[0].functions[0].result.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let scope = interpreter.create_cancellation_scope();

        let result = interpreter
            .create_settled_native_async_entry_task(&scope, result_type, RuntimeValue::Integer(42))
            .unwrap();
        let RuntimeValue::Task(task) = result else {
            panic!("async native entries are represented by an owned task");
        };
        assert_eq!(
            interpreter.task_result(task),
            Some(Ok(RuntimeValue::Integer(42)))
        );
        assert!(
            interpreter
                .state
                .tasks
                .get(task)
                .unwrap()
                .cancellation_scope
                .as_ref()
                .is_some_and(|task_scope| Arc::ptr_eq(&task_scope.state, &scope.state))
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_task_continuation_is_root_safe_and_receives_dependency_outcome() {
        crate::isolate_test!(
            native_task_continuation_is_root_safe_and_receives_dependency_outcome,
            __isolated_body_native_task_continuation_is_root_safe_and_receives_dependency_outcome
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_task_continuation_is_root_safe_and_receives_dependency_outcome() {
        use crate::native_abi::VjValue;

        let tree = TempTree::new();
        let session =
            tree.checked("async func waitFor(task: Task<int>) -> int { return await task; }\n");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let function = &cfg.modules[0].functions[0];
        let result_type = function.result.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        let dependency = interpreter.create_pending_task(result_type).unwrap();
        let waiter = interpreter.create_pending_task(result_type).unwrap();
        let dependency_handle = interpreter.state.encode_native_task(dependency).unwrap();
        assert_eq!(
            interpreter.state.decode_native_task(dependency_handle),
            Ok(dependency)
        );
        {
            let record = interpreter.state.tasks.get_mut(waiter).unwrap();
            record.state = RuntimeTaskState::Waiting;
            record.waiting_on = Some(dependency);
            let mut activation = crate::native_baseline::NativeActivation::default();
            activation.awaited_task = dependency_handle;
            record.continuation = Some(TaskContinuation::Native {
                activation,
                entry: None,
            });
        }
        interpreter
            .state
            .tasks
            .get_mut(dependency)
            .unwrap()
            .waiters
            .push(waiter);

        interpreter
            .state
            .settle_task(dependency, Ok(RuntimeValue::Integer(42)));

        let record = interpreter.state.tasks.get(waiter).unwrap();
        assert!(matches!(record.state, RuntimeTaskState::Runnable));
        assert_eq!(record.waiting_on, None);
        assert_eq!(interpreter.state.ready.front(), Some(&waiter));
        let Some(TaskContinuation::Native { activation, .. }) = &record.continuation else {
            panic!("native continuation remains owned by its task after wakeup");
        };
        assert_eq!(activation.awaited_task, VjValue::null());
        assert_eq!(activation.resume_outcome(), Ok(VjValue::integer(42)));
        interpreter.visit_task_roots(waiter, &mut |_| {}).unwrap();
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_task_settlement_reuses_and_roots_the_native_result_handle() {
        crate::isolate_test!(
            native_task_settlement_reuses_and_roots_the_native_result_handle,
            __isolated_body_native_task_settlement_reuses_and_roots_the_native_result_handle
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_task_settlement_reuses_and_roots_the_native_result_handle() {
        let tree = TempTree::new();
        let session = tree.checked("async func produce() -> string { return \"result\"; }\n");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let result_type = cfg.modules[0].functions[0].result.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        for index in 0..crate::native_values::NATIVE_VALUE_SWEEP_INTERVAL - 1 {
            interpreter
                .state
                .native_values
                .insert(RuntimeValue::String(Arc::from(format!("discard-{index}"))))
                .unwrap();
        }
        let value = RuntimeValue::String(Arc::from("stable native result"));
        let native_result = interpreter
            .state
            .native_values
            .insert(value.clone())
            .unwrap();
        assert!(interpreter.state.native_values.collection_due());

        let dependency = interpreter.create_pending_task(result_type).unwrap();
        let waiter = interpreter.create_pending_task(result_type).unwrap();
        {
            let record = interpreter.state.tasks.get_mut(waiter).unwrap();
            record.state = RuntimeTaskState::Waiting;
            record.waiting_on = Some(dependency);
            record.continuation = Some(TaskContinuation::Native {
                activation: crate::native_baseline::NativeActivation::default(),
                entry: None,
            });
        }
        interpreter
            .state
            .tasks
            .get_mut(dependency)
            .unwrap()
            .waiters
            .push(waiter);

        interpreter
            .state
            .settle_task_with_native_value(dependency, Ok(None), Some(native_result));

        assert!(!interpreter.state.native_values.collection_due());
        assert_eq!(
            interpreter.state.native_values.get(native_result),
            Ok(&value)
        );
        assert!(matches!(
            &interpreter.state.tasks.get(dependency).unwrap().state,
            RuntimeTaskState::FulfilledNative(result) if *result == native_result
        ));
        let Some(TaskContinuation::Native { activation, .. }) = interpreter
            .state
            .tasks
            .get(waiter)
            .and_then(|record| record.continuation.as_ref())
        else {
            panic!("native waiter continuation was not retained");
        };
        assert_eq!(activation.resume_outcome(), Ok(native_result));
        assert_eq!(interpreter.task_result(dependency), Some(Ok(value)));
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn invalid_native_root_fails_before_sweep_and_next_epoch_recovers() {
        crate::isolate_test!(
            invalid_native_root_fails_before_sweep_and_next_epoch_recovers,
            __isolated_body_invalid_native_root_fails_before_sweep_and_next_epoch_recovers
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_invalid_native_root_fails_before_sweep_and_next_epoch_recovers() {
        let tree = TempTree::new();
        let session = tree.checked("func entry() -> int { return 1; }\n");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        let live = interpreter
            .state
            .native_values
            .insert(RuntimeValue::String(Arc::from("live")))
            .unwrap();
        for index in 0..crate::native_values::NATIVE_VALUE_SWEEP_INTERVAL - 1 {
            interpreter
                .state
                .native_values
                .insert(RuntimeValue::String(Arc::from(format!(
                    "transient-{index}"
                ))))
                .unwrap();
        }
        let stale = interpreter
            .state
            .native_values
            .insert(RuntimeValue::String(Arc::from("stale")))
            .unwrap();
        interpreter.state.native_values.release(stale).unwrap();
        assert!(interpreter.state.native_values.collection_due());

        interpreter.state.begin_native_safepoint(vec![stale]);
        assert_eq!(
            interpreter
                .state
                .sweep_native_values_if_due()
                .unwrap_err()
                .kind,
            RuntimeErrorKind::InvalidHeapHandle
        );
        assert_eq!(
            interpreter.state.native_values.get(live),
            Ok(&RuntimeValue::String(Arc::from("live")))
        );
        interpreter.state.end_native_safepoint().unwrap();

        interpreter.state.begin_native_safepoint(vec![live]);
        interpreter
            .state
            .sweep_native_values_if_due()
            .expect("a fresh mark epoch completes after the rejected root");
        assert_eq!(
            interpreter.state.native_values.get(live),
            Ok(&RuntimeValue::String(Arc::from("live")))
        );
        assert_eq!(interpreter.state.native_values.live_len(), 1);
        interpreter.state.end_native_safepoint().unwrap();
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_nullable_heap_sentinel_is_ignored_by_runtime_root_visitor() {
        crate::isolate_test!(
            native_nullable_heap_sentinel_is_ignored_by_runtime_root_visitor,
            __isolated_body_native_nullable_heap_sentinel_is_ignored_by_runtime_root_visitor
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_nullable_heap_sentinel_is_ignored_by_runtime_root_visitor() {
        let tree = TempTree::new();
        let session = tree.checked("func main() -> int { return 0; }\n");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let nullable_sentinel = crate::native_abi::VjValue {
            tag: crate::native_abi::VJ_VALUE_HEAP_HANDLE,
            auxiliary: interpreter.state.native_value_arena_id(),
            payload: 0,
        };
        interpreter
            .state
            .active_native_roots
            .push(vec![nullable_sentinel]);

        let mut visited_values = 0;
        interpreter
            .visit_runtime_roots(None, &mut |root| {
                if matches!(root, RuntimeRoot::Value(_)) {
                    visited_values += 1;
                }
            })
            .unwrap();
        assert_eq!(visited_values, 0);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn suspended_native_value_handles_keep_nested_closure_cells_alive() {
        crate::isolate_test!(
            suspended_native_value_handles_keep_nested_closure_cells_alive,
            __isolated_body_suspended_native_value_handles_keep_nested_closure_cells_alive
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_store_lookup_defers_slot_check_to_the_store() {
        crate::isolate_test!(
            native_store_lookup_defers_slot_check_to_the_store,
            __isolated_body_native_store_lookup_defers_slot_check_to_the_store
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_store_lookup_defers_slot_check_to_the_store() {
        use crate::native_abi::VjValue;

        let tree = TempTree::new();
        let session = tree.checked("func entry() -> int { return 1; }\n");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        let array = interpreter
            .state
            .native_values
            .insert_int_array(vec![7])
            .unwrap();
        let owner_local = VjValue {
            auxiliary: 0,
            ..array
        };
        let lookup = interpreter
            .state
            .normalize_native_heap_handle(owner_local)
            .unwrap();
        assert_eq!(lookup.auxiliary, interpreter.state.native_value_arena_id());
        assert_eq!(interpreter.state.native_values.array_len(lookup), Ok(1));

        let stale = interpreter
            .state
            .native_values
            .insert(RuntimeValue::String(Arc::from("stale")))
            .unwrap();
        interpreter.state.native_values.release(stale).unwrap();
        let stale_owner_local = VjValue {
            auxiliary: 0,
            ..stale
        };
        match interpreter
            .state
            .normalize_native_heap_handle(stale_owner_local)
        {
            Ok(stale_lookup) => assert_eq!(
                interpreter.state.native_values.get(stale_lookup),
                Err(crate::native_values::NativeValueError::StaleOrInvalidHandle)
            ),
            Err(error) => assert_eq!(error.kind, RuntimeErrorKind::InvalidHeapHandle),
        }
        assert_eq!(
            interpreter
                .state
                .decode_native_heap_value_at(stale_owner_local, "test.stale_owner_local")
                .unwrap_err()
                .kind,
            RuntimeErrorKind::InvalidHeapHandle
        );

        let mut foreign_store = crate::native_values::NativeValueStore::new().unwrap();
        let foreign = foreign_store
            .insert(RuntimeValue::String(Arc::from("foreign")))
            .unwrap();
        assert_eq!(
            interpreter
                .state
                .normalize_native_heap_handle(foreign)
                .unwrap_err()
                .kind,
            RuntimeErrorKind::InvalidHeapHandle
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_heap_decoder_materializes_each_stored_representation() {
        crate::isolate_test!(
            native_heap_decoder_materializes_each_stored_representation,
            __isolated_body_native_heap_decoder_materializes_each_stored_representation
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_heap_decoder_materializes_each_stored_representation() {
        use crate::native_abi::VjValue;
        use crate::native_values::NativeStructField;

        let tree = TempTree::new();
        let session = tree.checked(
            "struct Box { value: int }\nfunc entry() -> Box { return Box { value: 9 }; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let box_type = cfg.modules[0].functions[0].result.unwrap();
        let int_type = cfg
            .types()
            .indexed_types()
            .find_map(|(id, kind)| {
                matches!(kind, TypeKind::Builtin(BuiltinType::Int)).then_some(id)
            })
            .unwrap();
        let TypeKind::Nominal { declaration, .. } = cfg.types().get(box_type).unwrap() else {
            panic!("Box type must be nominal");
        };
        let declaration = *declaration;

        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let string = interpreter
            .state
            .native_values
            .insert(RuntimeValue::String(Arc::from("decoded")))
            .unwrap();
        assert_eq!(
            interpreter
                .state
                .decode_native_heap_value_at(string, "test.runtime_string")
                .unwrap(),
            RuntimeValue::String(Arc::from("decoded"))
        );

        let bytes = interpreter
            .state
            .native_values
            .insert(RuntimeValue::Bytes(Bytes::from_static(&[1_u8, 2_u8])))
            .unwrap();
        assert_eq!(
            interpreter
                .state
                .decode_native_heap_value_at(bytes, "test.runtime_bytes")
                .unwrap(),
            RuntimeValue::Bytes(Bytes::from_static(&[1_u8, 2_u8]))
        );

        let array = interpreter
            .state
            .native_values
            .insert_native_array(int_type, vec![VjValue::integer(7)])
            .unwrap();
        assert_eq!(
            interpreter
                .state
                .decode_native_heap_value_at(array, "test.native_array")
                .unwrap(),
            RuntimeValue::Array(Arc::new(vec![RuntimeValue::Integer(7)]))
        );

        let native_struct = interpreter
            .state
            .native_values
            .insert_native_struct(
                box_type,
                vec![NativeStructField {
                    name: "value".to_owned(),
                    ty: int_type,
                    value: VjValue::integer(9),
                }],
            )
            .unwrap();
        let RuntimeValue::Struct {
            declaration: decoded_declaration,
            type_arguments,
            fields,
        } = interpreter
            .state
            .decode_native_heap_value_at(native_struct, "test.native_struct")
            .unwrap()
        else {
            panic!("native struct must decode to a runtime struct");
        };
        assert_eq!(decoded_declaration, declaration);
        assert!(type_arguments.is_empty());
        assert_eq!(
            fields.as_ref(),
            [("value".to_owned(), RuntimeValue::Integer(9))]
        );

        interpreter.state.native_values.release(string).unwrap();
        assert_eq!(
            interpreter
                .state
                .decode_native_heap_value_at(string, "test.stale_handle")
                .unwrap_err()
                .kind,
            RuntimeErrorKind::InvalidHeapHandle
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_suspended_native_value_handles_keep_nested_closure_cells_alive() {
        use crate::native_abi::VjValue;
        use crate::typed_hir::ClosureCodeId;

        let tree = TempTree::new();
        let session =
            tree.checked("async func waitFor(task: Task<int>) -> int { return await task; }\n");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let result_type = cfg.modules[0].functions[0].result.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        let task = interpreter.create_pending_task(result_type).unwrap();
        let cell = interpreter
            .state
            .heap
            .allocate(RuntimeHeapObject::Cell(RuntimeValue::String(Arc::from(
                "captured while suspended",
            ))))
            .unwrap();
        let closure = interpreter
            .state
            .heap
            .allocate(RuntimeHeapObject::Closure {
                code: ClosureCodeId {
                    module: ModuleId::from_index(0),
                    span: Span { start: 0, end: 0 },
                },
                captures: RuntimeClosureCaptures::Interpreter(vec![RuntimeValue::Cell(cell)]),
            })
            .unwrap();
        let closure_value = interpreter
            .state
            .native_values
            .insert(RuntimeValue::Closure(closure))
            .unwrap();
        let mut activation = crate::native_baseline::NativeActivation::default();
        activation.set_test_continuation_slot(0, closure_value);
        {
            let record = interpreter.state.tasks.get_mut(task).unwrap();
            record.state = RuntimeTaskState::Waiting;
            record.continuation = Some(TaskContinuation::Native {
                activation,
                entry: None,
            });
        }

        interpreter
            .collect_unreachable_runtime()
            .expect("the parked native handle is a precise root");
        assert!(interpreter.state.heap.get(closure).is_ok());
        assert!(interpreter.state.heap.get(cell).is_ok());

        let Some(TaskContinuation::Native { activation, .. }) = interpreter
            .state
            .tasks
            .get_mut(task)
            .and_then(|record| record.continuation.as_mut())
        else {
            panic!("the waiting task retains its native activation");
        };
        activation.set_test_continuation_slot(0, VjValue::null());

        let (_, reclaimed_heap) = interpreter.collect_unreachable_runtime().unwrap();
        assert_eq!(reclaimed_heap, 2);
        assert_eq!(
            interpreter.state.native_values.get(closure_value),
            Err(crate::native_values::NativeValueError::StaleOrInvalidHandle)
        );
        assert!(interpreter.state.heap.get(closure).is_err());
        assert!(interpreter.state.heap.get(cell).is_err());
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn active_native_helper_roots_keep_dynamic_values_alive_until_helper_returns() {
        crate::isolate_test!(active_native_helper_roots_keep_dynamic_values_alive_until_helper_returns, __isolated_body_active_native_helper_roots_keep_dynamic_values_alive_until_helper_returns);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_active_native_helper_roots_keep_dynamic_values_alive_until_helper_returns() {
        use crate::typed_hir::ClosureCodeId;

        let tree = TempTree::new();
        let session = tree.checked("func entry() -> int { return 1; }\n");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let cell = interpreter
            .state
            .heap
            .allocate(RuntimeHeapObject::Cell(RuntimeValue::String(Arc::from(
                "live during native helper",
            ))))
            .unwrap();
        let closure = interpreter
            .state
            .heap
            .allocate(RuntimeHeapObject::Closure {
                code: ClosureCodeId {
                    module: ModuleId::from_index(0),
                    span: Span { start: 0, end: 0 },
                },
                captures: RuntimeClosureCaptures::Interpreter(vec![RuntimeValue::Cell(cell)]),
            })
            .unwrap();
        let handle = interpreter
            .state
            .native_values
            .insert(RuntimeValue::Closure(closure))
            .unwrap();
        let transient = (0..crate::native_values::NATIVE_VALUE_SWEEP_INTERVAL)
            .map(|index| {
                interpreter
                    .state
                    .native_values
                    .insert(RuntimeValue::String(Arc::from(format!(
                        "transient-{index}"
                    ))))
                    .unwrap()
            })
            .last()
            .unwrap();

        interpreter.state.begin_native_safepoint(vec![handle]);
        interpreter
            .state
            .sweep_native_values_if_due()
            .expect("native-value pressure sweeps against active and parked roots");
        assert_eq!(interpreter.state.native_values.live_len(), 1);
        assert_eq!(
            interpreter.state.native_values.get(transient),
            Err(crate::native_values::NativeValueError::StaleOrInvalidHandle)
        );
        interpreter
            .collect_unreachable_runtime()
            .expect("an active native helper handle is a precise root");
        assert!(interpreter.state.heap.get(closure).is_ok());
        assert!(interpreter.state.heap.get(cell).is_ok());

        interpreter.state.end_native_safepoint().unwrap();
        let (_, reclaimed_heap) = interpreter.collect_unreachable_runtime().unwrap();
        assert_eq!(reclaimed_heap, 2);
        assert_eq!(
            interpreter.state.native_values.get(handle),
            Err(crate::native_values::NativeValueError::StaleOrInvalidHandle)
        );
        assert!(interpreter.state.heap.get(closure).is_err());
        assert!(interpreter.state.heap.get(cell).is_err());
    }

    #[cfg(any(feature = "solution-native-baseline",))]
    #[test]
    fn native_task_handle_rejects_reused_slot_with_stale_generation() {
        crate::isolate_test!(
            native_task_handle_rejects_reused_slot_with_stale_generation,
            __isolated_body_native_task_handle_rejects_reused_slot_with_stale_generation
        );
    }

    #[cfg(any(feature = "solution-native-baseline",))]
    #[allow(dead_code)]
    fn __isolated_body_native_task_handle_rejects_reused_slot_with_stale_generation() {
        let tree = TempTree::new();
        let session =
            tree.checked("async func waitFor(task: Task<int>) -> int { return await task; }\n");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let result_type = cfg.modules[0].functions[0].result.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        let original = interpreter.create_pending_task(result_type).unwrap();
        let stale_handle = interpreter.state.encode_native_task(original).unwrap();
        assert!(interpreter.state.tasks.release(original));
        let replacement = interpreter.create_pending_task(result_type).unwrap();
        assert_eq!(replacement.slot, original.slot);
        assert_ne!(replacement.generation, original.generation);
        assert_eq!(
            interpreter.state.decode_native_task(stale_handle),
            Err(RuntimeError::global(RuntimeErrorKind::UnknownTask))
        );
        assert_eq!(
            interpreter
                .state
                .decode_native_task(interpreter.state.encode_native_task(replacement).unwrap()),
            Ok(replacement)
        );
    }

    #[cfg(any())]
    #[test]
    fn cpp_task_handle_in_active_engine_roots_keeps_task_alive() {
        crate::isolate_test!(
            cpp_task_handle_in_active_engine_roots_keeps_task_alive,
            __isolated_body_cpp_task_handle_in_active_engine_roots_keeps_task_alive
        );
    }

    #[cfg(any())]
    #[allow(dead_code)]
    fn __isolated_body_cpp_task_handle_in_active_engine_roots_keeps_task_alive() {
        let tree = TempTree::new();
        let session =
            tree.checked("async func waitFor(task: Task<int>) -> int { return await task; }\n");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let result_type = cfg.modules[0].functions[0].result.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        let task = interpreter.create_pending_task(result_type).unwrap();
        interpreter
            .state
            .settle_task(task, Ok(RuntimeValue::Integer(7)));
        let handle = interpreter.state.encode_native_task(task).unwrap();
        interpreter.state.begin_native_safepoint(vec![handle]);

        assert_eq!(interpreter.collect_unreachable_tasks().unwrap(), 0);
        assert!(interpreter.state.tasks.get(task).is_some());

        let mut other_host = NoHostFunctions;
        let mut other_interpreter = Interpreter::new(&cfg, &mut other_host).unwrap();
        let other_task = other_interpreter.create_pending_task(result_type).unwrap();
        assert_eq!(other_task.slot, task.slot);
        assert_eq!(other_task.generation, task.generation);
        assert_ne!(other_task.arena, task.arena);
        assert_eq!(
            other_interpreter.state.decode_native_task(handle),
            Err(RuntimeError::global(RuntimeErrorKind::UnknownTask))
        );

        interpreter.state.end_native_safepoint().unwrap();
        assert_eq!(interpreter.collect_unreachable_tasks().unwrap(), 1);
        assert!(interpreter.state.tasks.get(task).is_none());
    }

    #[test]
    fn task_handles_cannot_alias_across_interpreters() {
        crate::isolate_test!(
            task_handles_cannot_alias_across_interpreters,
            __isolated_body_task_handles_cannot_alias_across_interpreters
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_task_handles_cannot_alias_across_interpreters() {
        let tree = TempTree::new();
        let session =
            tree.checked("async func waitFor(task: Task<int>) -> int { return await task; }\n");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let function = &cfg.modules[0].functions[0];
        let result_type = awaited_result_type(&cfg, function);
        let mut first_host = NoHostFunctions;
        let mut second_host = NoHostFunctions;
        let mut first = Interpreter::new(&cfg, &mut first_host).unwrap();
        let mut second = Interpreter::new(&cfg, &mut second_host).unwrap();
        let first_task = first.create_pending_task(result_type).unwrap();
        let second_task = second.create_pending_task(result_type).unwrap();

        assert_eq!(first_task.slot, second_task.slot);
        assert_eq!(first_task.generation, second_task.generation);
        assert_ne!(first_task.arena, second_task.arena);
        assert_eq!(
            first
                .settle_task(second_task, Ok(RuntimeValue::Integer(1)))
                .unwrap_err()
                .kind,
            RuntimeErrorKind::UnknownTask
        );
        assert_eq!(first.task_result(first_task), None);
        assert_eq!(second.task_result(second_task), None);
        assert!(
            first
                .settle_task(first_task, Ok(RuntimeValue::Integer(2)))
                .unwrap()
        );
        assert_eq!(
            first.task_result(first_task),
            Some(Ok(RuntimeValue::Integer(2)))
        );
        assert_eq!(
            second.retain_task(first_task).unwrap_err().kind,
            RuntimeErrorKind::UnknownTask
        );
        let first_scope = first.create_cancellation_scope();
        assert_eq!(
            second
                .invoke_in_scope(&first_scope, function.declaration.unwrap(), Vec::new())
                .unwrap_err()
                .kind,
            RuntimeErrorKind::ForeignCancellationScope
        );
    }

    #[test]
    fn cancellation_scopes_propagate_to_async_children_without_crossing_siblings() {
        crate::isolate_test!(cancellation_scopes_propagate_to_async_children_without_crossing_siblings, __isolated_body_cancellation_scopes_propagate_to_async_children_without_crossing_siblings);
    }

    #[allow(dead_code)]
    fn __isolated_body_cancellation_scopes_propagate_to_async_children_without_crossing_siblings() {
        let tree = TempTree::new();
        let session = tree.checked(
            "async func child(task: Task<int>) -> int { return await task; }\nasync func parent(task: Task<int>) -> int { return await child(task); }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let functions = &cfg.modules[0].functions;
        let child = functions[0].declaration.unwrap();
        let parent = functions[1].declaration.unwrap();
        let result_type = awaited_result_type(&cfg, &functions[0]);
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let root_scope = interpreter.create_cancellation_scope();
        let cancelled_scope = root_scope.child();
        let sibling_scope = root_scope.child();
        let cancelled_dependency = interpreter.create_pending_task(result_type).unwrap();
        let sibling_dependency = interpreter.create_pending_task(result_type).unwrap();
        let RuntimeValue::Task(cancelled_parent) = interpreter
            .invoke_in_scope(
                &cancelled_scope,
                parent,
                vec![RuntimeValue::Task(cancelled_dependency)],
            )
            .unwrap()
        else {
            panic!("async parent returns a task handle");
        };
        let RuntimeValue::Task(sibling_task) = interpreter
            .invoke_in_scope(
                &sibling_scope,
                child,
                vec![RuntimeValue::Task(sibling_dependency)],
            )
            .unwrap()
        else {
            panic!("async child returns a task handle");
        };

        cancelled_scope.cancel();
        assert!(cancelled_scope.is_cancelled());
        assert!(!sibling_scope.is_cancelled());
        assert!(interpreter.process_cancellations() > 0);
        assert_eq!(
            interpreter
                .task_result(cancelled_parent)
                .unwrap()
                .unwrap_err()
                .kind,
            RuntimeErrorKind::Cancelled,
            "a waiter must be cancelled without waiting for its dependency to settle"
        );
        assert!(
            interpreter
                .state
                .tasks
                .get(cancelled_dependency)
                .unwrap()
                .waiters
                .is_empty()
        );
        assert!(
            interpreter
                .settle_task(cancelled_dependency, Ok(RuntimeValue::Integer(10)))
                .unwrap()
        );
        assert!(
            interpreter
                .settle_task(sibling_dependency, Ok(RuntimeValue::Integer(20)))
                .unwrap()
        );

        assert_eq!(
            interpreter
                .task_result(cancelled_parent)
                .unwrap()
                .unwrap_err()
                .kind,
            RuntimeErrorKind::Cancelled
        );
        assert_eq!(
            interpreter.task_result(sibling_task),
            Some(Ok(RuntimeValue::Integer(20)))
        );
        root_scope.cancel();
        assert!(sibling_scope.is_cancelled());
        assert_eq!(
            interpreter.task_result(sibling_task),
            Some(Ok(RuntimeValue::Integer(20))),
            "cancellation cannot rewrite a task that already reached its terminal result"
        );
    }

    #[test]
    fn cancelled_file_scope_does_not_delete_a_sibling_replacement() {
        crate::isolate_test!(
            cancelled_file_scope_does_not_delete_a_sibling_replacement,
            __isolated_body_cancelled_file_scope_does_not_delete_a_sibling_replacement
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_cancelled_file_scope_does_not_delete_a_sibling_replacement() {
        let root = std::env::temp_dir().join(format!(
            "vj-filesystem-scope-replacement-{}-{}",
            std::process::id(),
            NEXT_TEMP_ID.fetch_add(1, Ordering::Relaxed)
        ));
        fs::create_dir(&root).expect("create isolated filesystem scope test root");
        struct Root(PathBuf);
        impl Drop for Root {
            fn drop(&mut self) {
                let _ = fs::remove_dir_all(&self.0);
            }
        }

        let _root = Root(root.clone());
        let path = root.join("provisional");
        let path = path.to_str().expect("temporary path is UTF-8");
        let first_scope = CancellationScope {
            arena: 0,
            state: Arc::new(CancellationState {
                request: None,
                cancelled: Arc::new(AtomicBool::new(false)),
                parent: None,
            }),
        };
        let resources =
            std::sync::Mutex::new(crate::filesystem_runtime::ScopedResources::default());
        let cwd = root.as_path();

        assert!(
            crate::filesystem_runtime::run_async(
                cwd,
                &first_scope.downgrade(),
                crate::filesystem_runtime::AsyncOperation::WriteBytesNew,
                path,
                b"first",
                &resources,
            )
            .expect("first scope creates provisional file")
        );
        assert!(
            crate::filesystem_runtime::run_sync(
                cwd,
                crate::filesystem_runtime::AsyncOperation::RemoveFile,
                path,
                &[],
                &resources,
            )
            .expect("sibling removes provisional file")
        );
        assert!(
            crate::filesystem_runtime::run_sync(
                cwd,
                crate::filesystem_runtime::AsyncOperation::WriteBytesNew,
                path,
                b"replacement",
                &resources,
            )
            .expect("sibling creates replacement")
        );

        first_scope.cancel();
        crate::filesystem_runtime::prune_scopes(&resources);

        assert_eq!(fs::read(root.join("provisional")).unwrap(), b"replacement");
    }

    #[test]
    fn cancelled_file_scope_does_not_delete_a_path_alias_replacement() {
        crate::isolate_test!(
            cancelled_file_scope_does_not_delete_a_path_alias_replacement,
            __isolated_body_cancelled_file_scope_does_not_delete_a_path_alias_replacement
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_cancelled_file_scope_does_not_delete_a_path_alias_replacement() {
        let root = std::env::temp_dir().join(format!(
            "vj-filesystem-scope-alias-replacement-{}-{}",
            std::process::id(),
            NEXT_TEMP_ID.fetch_add(1, Ordering::Relaxed)
        ));
        fs::create_dir(&root).expect("create isolated filesystem scope test root");
        struct Root(PathBuf);
        impl Drop for Root {
            fn drop(&mut self) {
                let _ = fs::remove_dir_all(&self.0);
            }
        }
        let _root = Root(root.clone());
        fs::create_dir(root.join("sub")).expect("create existing path component");
        let first_scope = CancellationScope {
            arena: 0,
            state: Arc::new(CancellationState {
                request: None,
                cancelled: Arc::new(AtomicBool::new(false)),
                parent: None,
            }),
        };
        let resources =
            std::sync::Mutex::new(crate::filesystem_runtime::ScopedResources::default());
        let cwd = root.as_path();

        assert!(
            crate::filesystem_runtime::run_async(
                cwd,
                &first_scope.downgrade(),
                crate::filesystem_runtime::AsyncOperation::WriteBytesNew,
                "sub/../provisional",
                b"first",
                &resources,
            )
            .expect("first scope creates provisional file through a path alias")
        );
        assert!(
            crate::filesystem_runtime::run_sync(
                cwd,
                crate::filesystem_runtime::AsyncOperation::RemoveFile,
                "provisional",
                &[],
                &resources,
            )
            .expect("sibling removes provisional file through canonical path")
        );
        assert!(
            crate::filesystem_runtime::run_sync(
                cwd,
                crate::filesystem_runtime::AsyncOperation::WriteBytesNew,
                "provisional",
                b"replacement",
                &resources,
            )
            .expect("sibling creates replacement through canonical path")
        );

        first_scope.cancel();
        crate::filesystem_runtime::prune_scopes(&resources);

        assert_eq!(fs::read(root.join("provisional")).unwrap(), b"replacement");
    }

    #[test]
    fn cancellation_is_observed_at_loop_backedges() {
        crate::isolate_test!(
            cancellation_is_observed_at_loop_backedges,
            __isolated_body_cancellation_is_observed_at_loop_backedges
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_cancellation_is_observed_at_loop_backedges() {
        use std::time::Duration;

        let tree = TempTree::new();
        let session = tree.checked("func spin() { while (true) {} }\n");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let entry = cfg.modules[0].functions[0].declaration.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let scope = interpreter.create_cancellation_scope();
        let cancel_signal = scope.clone();
        let canceller = std::thread::spawn(move || {
            std::thread::sleep(Duration::from_millis(10));
            cancel_signal.cancel();
        });

        let error = interpreter
            .invoke_in_scope(&scope, entry, Vec::new())
            .unwrap_err();
        canceller.join().unwrap();
        assert_eq!(error.kind, RuntimeErrorKind::Cancelled);
    }

    #[test]
    fn suspension_spills_live_ssa_values_across_the_await_edge() {
        crate::isolate_test!(
            suspension_spills_live_ssa_values_across_the_await_edge,
            __isolated_body_suspension_spills_live_ssa_values_across_the_await_edge
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_suspension_spills_live_ssa_values_across_the_await_edge() {
        let tree = TempTree::new();
        let session = tree.checked(
            "func add(left: int, right: int) -> int { return left + right; }\nasync func addAfter(task: Task<int>) -> int { return add(20, await task); }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let function = &cfg.modules[0].functions[1];
        let result_type = awaited_result_type(&cfg, function);
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let pending = interpreter.create_pending_task(result_type).unwrap();
        let RuntimeValue::Task(task) = interpreter
            .invoke(
                function.declaration.unwrap(),
                vec![RuntimeValue::Task(pending)],
            )
            .unwrap()
        else {
            panic!("async calls return task handles");
        };
        interpreter
            .settle_task(pending, Ok(RuntimeValue::Integer(22)))
            .unwrap();
        assert_eq!(
            interpreter.task_result(task),
            Some(Ok(RuntimeValue::Integer(42)))
        );
    }

    #[test]
    fn host_tasks_inherit_cancellation_scope_and_cancel_before_settlement() {
        crate::isolate_test!(
            host_tasks_inherit_cancellation_scope_and_cancel_before_settlement,
            __isolated_body_host_tasks_inherit_cancellation_scope_and_cancel_before_settlement
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_host_tasks_inherit_cancellation_scope_and_cancel_before_settlement() {
        use std::cell::RefCell;
        use std::rc::Rc;

        struct AsyncHost {
            result_type: TypeId,
            pending: Rc<RefCell<Option<TaskId>>>,
            observed_scope: Rc<RefCell<Option<CancellationScope>>>,
        }

        impl HostFunctions for AsyncHost {
            fn call(
                &mut self,
                _function: ResolvedValue,
                _arguments: &[RuntimeValue],
                tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                *self.observed_scope.borrow_mut() = tasks.cancellation_scope();
                let task = tasks
                    .create_pending_task(self.result_type)
                    .map_err(|error| format!("could not create host task: {:?}", error.kind))?;
                *self.pending.borrow_mut() = Some(task);
                Ok(RuntimeValue::Task(task))
            }
        }

        let tree = TempTree::new();
        let session = tree.checked("async func main() -> int { return await fetch(); }\n");
        let prelude = PreludeSymbols::from_functions([(
            "fetch",
            crate::types::ExternalFunctionSignature {
                parameters: Vec::new(),
                result: crate::types::ExternalType::Task(Box::new(
                    crate::types::ExternalType::Builtin(BuiltinType::Int),
                )),
            },
        )])
        .unwrap();
        let checked = CheckedProgram::check(&session, &prelude).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let main = cfg.modules[0].functions[0].declaration.unwrap();
        let result_type = cfg.modules[0].functions[0]
            .blocks
            .iter()
            .find_map(|block| match block.terminator {
                CfgTerminator::Suspend { result_type, .. } => Some(result_type),
                _ => None,
            })
            .unwrap();
        let pending_handle = Rc::new(RefCell::new(None));
        let observed_scope = Rc::new(RefCell::new(None));
        let mut host = AsyncHost {
            result_type,
            pending: pending_handle.clone(),
            observed_scope: observed_scope.clone(),
        };
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let scope = interpreter.create_cancellation_scope();
        let RuntimeValue::Task(main_task) = interpreter
            .run_entry_in_scope(&scope, main, Vec::new())
            .unwrap()
        else {
            panic!("async entry returns a task handle");
        };
        let host_task = pending_handle.borrow().unwrap();
        assert!(
            observed_scope
                .borrow()
                .as_ref()
                .is_some_and(|seen| { !seen.is_cancelled() })
        );
        assert_eq!(interpreter.task_result(main_task), None);
        assert_eq!(
            interpreter.state.tasks.get(main_task).unwrap().waiting_on,
            Some(host_task)
        );
        let dependency = interpreter.state.tasks.get(host_task).unwrap();
        assert!(dependency.waiters.contains(&main_task));
        scope.cancel();
        assert_eq!(interpreter.process_cancellations(), 1);
        let cancelled_waiter = interpreter.task_result(main_task);
        assert!(matches!(
            cancelled_waiter,
            Some(Err(RuntimeError {
                kind: RuntimeErrorKind::Cancelled,
                ..
            }))
        ));
        assert_eq!(
            interpreter.state.tasks.get(main_task).unwrap().waiting_on,
            None
        );
        let dependency = interpreter.state.tasks.get(host_task).unwrap();
        assert!(dependency.waiters.is_empty());
        assert_eq!(interpreter.task_result(host_task), None);
        assert_eq!(
            interpreter.settle_task(
                host_task,
                Ok(RuntimeValue::String(Arc::from("late result is discarded"))),
            ),
            Ok(true)
        );
        assert_eq!(
            interpreter.task_result(host_task),
            Some(Err(RuntimeError::global(RuntimeErrorKind::Cancelled)))
        );
        assert_eq!(interpreter.task_result(main_task), cancelled_waiter);
        assert_eq!(
            interpreter.settle_task(host_task, Ok(RuntimeValue::Integer(42))),
            Ok(false)
        );
        assert_eq!(
            interpreter.task_result(host_task),
            Some(Err(RuntimeError::global(RuntimeErrorKind::Cancelled)))
        );
        assert_eq!(interpreter.task_result(main_task), cancelled_waiter);
    }

    #[test]
    fn async_calls_run_hot_share_settled_results_and_ignore_duplicate_wakeups() {
        crate::isolate_test!(
            async_calls_run_hot_share_settled_results_and_ignore_duplicate_wakeups,
            __isolated_body_async_calls_run_hot_share_settled_results_and_ignore_duplicate_wakeups
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_async_calls_run_hot_share_settled_results_and_ignore_duplicate_wakeups() {
        let tree = TempTree::new();
        let session = tree.checked(
            "async func sumTwice(task: Task<int>, prefix: int) -> int { let saved: int = prefix + 1; let first: int = await task; let second: int = await task; return first + second + saved; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let function = &cfg.modules[0].functions[0];
        let declaration = function.declaration.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let pending = interpreter
            .create_pending_task(awaited_result_type(&cfg, function))
            .unwrap();
        let RuntimeValue::Task(task) = interpreter
            .invoke(
                declaration,
                vec![RuntimeValue::Task(pending), RuntimeValue::Integer(2)],
            )
            .unwrap()
        else {
            panic!("async calls return task handles");
        };
        let RuntimeValue::Task(second_waiter) = interpreter
            .invoke(
                declaration,
                vec![RuntimeValue::Task(pending), RuntimeValue::Integer(2)],
            )
            .unwrap()
        else {
            panic!("async calls return task handles");
        };
        assert_eq!(interpreter.task_result(task), None);
        assert!(
            interpreter
                .settle_task(pending, Ok(RuntimeValue::Integer(5)))
                .unwrap()
        );
        assert_eq!(
            interpreter.task_result(task),
            Some(Ok(RuntimeValue::Integer(13)))
        );
        assert_eq!(
            interpreter.task_result(second_waiter),
            Some(Ok(RuntimeValue::Integer(13)))
        );
        assert!(
            !interpreter
                .settle_task(pending, Ok(RuntimeValue::Integer(100)))
                .unwrap()
        );
        assert_eq!(
            interpreter.task_result(task),
            Some(Ok(RuntimeValue::Integer(13)))
        );
    }

    #[test]
    fn rejected_await_settles_async_task_with_the_same_failure() {
        crate::isolate_test!(
            rejected_await_settles_async_task_with_the_same_failure,
            __isolated_body_rejected_await_settles_async_task_with_the_same_failure
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_rejected_await_settles_async_task_with_the_same_failure() {
        let tree = TempTree::new();
        let session =
            tree.checked("async func waitFor(task: Task<int>) -> int { return await task; }\n");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let function = &cfg.modules[0].functions[0];
        let declaration = function.declaration.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let pending = interpreter
            .create_pending_task(awaited_result_type(&cfg, function))
            .unwrap();
        let RuntimeValue::Task(task) = interpreter
            .invoke(declaration, vec![RuntimeValue::Task(pending)])
            .unwrap()
        else {
            panic!("async calls return task handles");
        };
        let failure = RuntimeError::global(RuntimeErrorKind::HostFailure("io failed".to_owned()));
        assert!(
            interpreter
                .settle_task(pending, Err(failure.clone()))
                .unwrap()
        );
        assert_eq!(interpreter.task_result(task), Some(Err(failure)));
    }

    #[test]
    fn language_throw_retains_closure_across_rejected_await() {
        crate::isolate_test!(
            language_throw_retains_closure_across_rejected_await,
            __isolated_body_language_throw_retains_closure_across_rejected_await
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_language_throw_retains_closure_across_rejected_await() {
        let tree = TempTree::new();
        let session = tree.checked(r#"
            func raise() -> int {
                let captured = 41
                let work: func() -> int = () => captured + 1
                throw work
            }
            async func inner() -> int { return raise(); }
            async func main() -> int { return await inner(); }
        "#);
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let entry = cfg.modules[0].functions[2].declaration.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let RuntimeValue::Task(task) = interpreter.run_entry(entry, Vec::new()).unwrap() else {
            panic!("expected asynchronous entry task");
        };
        interpreter.retain_task(task).unwrap();
        interpreter.collect_unreachable_runtime().unwrap();

        let failure = interpreter.task_result(task).unwrap().unwrap_err();
        assert_eq!(failure.kind, RuntimeErrorKind::LanguageThrow);
        let closure = failure.thrown_value().expect("language throw carries a value");
        assert!(matches!(closure, RuntimeValue::Closure(_)));
        assert_eq!(interpreter.invoke_closure_value(closure, Vec::new()).unwrap(), RuntimeValue::Integer(42));
        interpreter.release_task(task).unwrap();
    }

    #[test]
    fn synchronous_call_frames_reuse_empty_slot_storage() {
        crate::isolate_test!(
            synchronous_call_frames_reuse_empty_slot_storage,
            __isolated_body_synchronous_call_frames_reuse_empty_slot_storage
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_synchronous_call_frames_reuse_empty_slot_storage() {
        let tree = TempTree::new();
        let session = tree.checked(
            "func increment(value: int) -> int { return value + 1; }\nfunc main() -> int { return increment(increment(40)); }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let entry = cfg.modules[0].functions[1].declaration.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        assert_eq!(
            interpreter.run_entry(entry, Vec::new()).unwrap(),
            RuntimeValue::Integer(42)
        );
        let pool = interpreter.state.recycled_frames.borrow();
        assert_eq!(
            pool.frames.len(),
            1,
            "the second same-shaped call reuses the first frame: {:?}",
            pool.frames
                .iter()
                .map(|frame| (frame.locals.capacity(), frame.values.capacity()))
                .collect::<Vec<_>>()
        );
        assert!(pool.frames[0].locals.values().next().is_none());
        assert!(pool.frames[0].values.values().next().is_none());
        assert!(pool.slot_count > 0);
    }

    #[test]
    fn suspended_execution_frame_resumes_with_live_local_state() {
        crate::isolate_test!(
            suspended_execution_frame_resumes_with_live_local_state,
            __isolated_body_suspended_execution_frame_resumes_with_live_local_state
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_suspended_execution_frame_resumes_with_live_local_state() {
        let tree = TempTree::new();
        let session = tree.checked(
            "async func waitAfter(task: Task<int>, prefix: int) -> int { let saved: int = prefix + 1; let result: int = await task; return result + saved; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let function = &cfg.modules[0].functions[0];
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let mut frame = ExecutionFrame {
            locals: {
                let mut locals = DenseLocalSlots::with_len(function.local_count);
                for (parameter, value) in function
                    .parameters
                    .iter()
                    .zip([RuntimeValue::Null, RuntimeValue::Integer(2)])
                {
                    let slot = function.slot_for_binding(parameter.binding).unwrap();
                    assert!(locals.insert(slot, value));
                }
                locals
            },
            values: DenseValueSlots::with_len(function.value_count),
            current: Some(function.entry),
            ..ExecutionFrame::default()
        };

        assert!(matches!(
            interpreter
                .run_frame_until_suspend(function, &mut frame, None)
                .unwrap(),
            FrameOutcome::Suspended {
                task: RuntimeValue::Null,
                ..
            }
        ));
        assert!(
            frame
                .locals
                .values()
                .any(|value| *value == RuntimeValue::Integer(3))
        );

        frame.resume_value = Some(Ok(RuntimeValue::Integer(40)));
        assert!(matches!(
            interpreter
                .run_frame_until_suspend(function, &mut frame, None)
                .unwrap(),
            FrameOutcome::Returned(RuntimeValue::Integer(43))
        ));
    }

    #[test]
    fn constructs_payload_enums_with_the_checked_variant_arity() {
        crate::isolate_test!(
            constructs_payload_enums_with_the_checked_variant_arity,
            __isolated_body_constructs_payload_enums_with_the_checked_variant_arity
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_constructs_payload_enums_with_the_checked_variant_arity() {
        let tree = TempTree::new();
        let session = tree.checked(
            "enum Answer { Number(int), Empty }\nfunc main() -> Answer { return Answer::Number(42); }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let entry = cfg.modules[0].functions[0].declaration.unwrap();
        let enum_declaration = DeclarationId {
            module: cfg.modules[0].module,
            item_index: 0,
        };
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        assert_eq!(
            interpreter.run_entry(entry, Vec::new()).unwrap(),
            RuntimeValue::Enum {
                declaration: enum_declaration,
                variant: 0,
                payload: Arc::from([RuntimeValue::Integer(42)]),
            }
        );
    }

    #[test]
    fn checks_numeric_literal_range_before_execution_and_accepts_minimum_int() {
        crate::isolate_test!(
            checks_numeric_literal_range_before_execution_and_accepts_minimum_int,
            __isolated_body_checks_numeric_literal_range_before_execution_and_accepts_minimum_int
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_checks_numeric_literal_range_before_execution_and_accepts_minimum_int() {
        let tree = TempTree::new();
        let session = tree.checked("func main() -> int { return -9223372036854775808; }\n");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let entry = cfg.modules[0].functions[0].declaration.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        assert_eq!(
            interpreter.run_entry(entry, Vec::new()).unwrap(),
            RuntimeValue::Integer(i64::MIN)
        );

        let out_of_range = tree.checked("func main() -> int { return 9223372036854775808; }\n");
        let diagnostics = match CheckedProgram::check(&out_of_range, &PreludeSymbols::default()) {
            Ok(_) => panic!("out-of-range integer literal passed full static checking"),
            Err(diagnostics) => diagnostics,
        };
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic
                .message
                .contains("runtime Int or finite Float range")
        }));

        let infinite_float = tree.checked("func main() -> float { return 1e999; }\n");
        let diagnostics = match CheckedProgram::check(&infinite_float, &PreludeSymbols::default()) {
            Ok(_) => panic!("out-of-range floating literal passed full static checking"),
            Err(diagnostics) => diagnostics,
        };
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic
                .message
                .contains("runtime Int or finite Float range")
        }));
    }

    #[test]
    fn module_initialization_success_and_failure_are_never_replayed() {
        crate::isolate_test!(
            module_initialization_success_and_failure_are_never_replayed,
            __isolated_body_module_initialization_success_and_failure_are_never_replayed
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_module_initialization_success_and_failure_are_never_replayed() {
        struct Counter {
            calls: usize,
            fail: bool,
        }

        impl HostFunctions for Counter {
            fn call(
                &mut self,
                _function: ResolvedValue,
                _arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                self.calls += 1;
                if self.fail {
                    Err("fixture failure".to_owned())
                } else {
                    Ok(RuntimeValue::Null)
                }
            }
        }

        let tree = TempTree::new();
        let session = tree.checked("touch();\nfunc main() -> void {}\n");
        let signature = crate::types::ExternalFunctionSignature {
            parameters: Vec::new(),
            result: crate::types::ExternalType::Builtin(crate::types::BuiltinType::Void),
        };
        let prelude = PreludeSymbols::from_functions([("touch", signature)]).unwrap();
        let checked = CheckedProgram::check(&session, &prelude).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let entry = cfg.modules[0].functions[0].declaration.unwrap();

        let mut success_host = Counter {
            calls: 0,
            fail: false,
        };
        let mut interpreter = Interpreter::new(&cfg, &mut success_host).unwrap();
        interpreter.run_entry(entry, Vec::new()).unwrap();
        interpreter.run_entry(entry, Vec::new()).unwrap();
        drop(interpreter);
        assert_eq!(success_host.calls, 1);

        let mut failing_host = Counter {
            calls: 0,
            fail: true,
        };
        let mut interpreter = Interpreter::new(&cfg, &mut failing_host).unwrap();
        let first = interpreter.run_entry(entry, Vec::new()).unwrap_err();
        let second = interpreter.run_entry(entry, Vec::new()).unwrap_err();
        assert_eq!(first, second);
        drop(interpreter);
        assert_eq!(failing_host.calls, 1);
    }

    #[test]
    fn escaping_closure_keeps_lexical_bindings_and_shared_mutation_alive() {
        crate::isolate_test!(
            escaping_closure_keeps_lexical_bindings_and_shared_mutation_alive,
            __isolated_body_escaping_closure_keeps_lexical_bindings_and_shared_mutation_alive
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_escaping_closure_keeps_lexical_bindings_and_shared_mutation_alive() {
        let tree = TempTree::new();
        let session = tree.checked(
            "func make(root: int) -> (int) -> int { var total: int = 0; return (delta: int) => { total = total + delta + root; return total; }; }\nfunc main() -> int { let update: (int) -> int = make(10); update(1); return update(1); }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let entry = cfg.modules[0]
            .functions
            .iter()
            .find(|function| function.declaration.unwrap().item_index == 1)
            .unwrap()
            .declaration
            .unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        assert_eq!(
            interpreter.run_entry(entry, Vec::new()).unwrap(),
            RuntimeValue::Integer(22)
        );
    }

    #[test]
    fn nested_async_call_keeps_shared_and_value_captures_after_suspend() {
        crate::isolate_test!(
            nested_async_call_keeps_shared_and_value_captures_after_suspend,
            __isolated_body_nested_async_call_keeps_shared_and_value_captures_after_suspend
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_nested_async_call_keeps_shared_and_value_captures_after_suspend() {
        let tree = TempTree::new();
        let session = tree.checked(
            r#"
            async func main(input: Task<int>) -> int {
                let increment: int = 3;
                var total: int = 0;
                let update: func(Task<int>) -> Task<int> = async (pending: Task<int>) => {
                    let value: int = await pending;
                    total = total + value + increment;
                    return total;
                };
                let first: int = await update(input);
                let second: int = await update(input);
                return first + second + total;
            }
            "#,
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let function = &cfg.modules[0].functions[0];
        let result_type = awaited_result_type(&cfg, &cfg.modules[0].closures[0]);
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let pending = interpreter.create_pending_task(result_type).unwrap();
        #[cfg(not(feature = "solution-native-baseline"))]
        let RuntimeValue::Task(parent) = interpreter
            .invoke(
                function.declaration.unwrap(),
                vec![RuntimeValue::Task(pending)],
            )
            .unwrap()
        else {
            panic!("async entry returns a task");
        };
        #[cfg(feature = "solution-native-baseline")]
        let parent = {
            let parent = interpreter
                .state
                .create_interpreted_task(function, vec![RuntimeValue::Task(pending)], Vec::new())
                .unwrap();
            start_task_immediately_from_native(
                &mut interpreter.state,
                &mut *interpreter.host,
                parent,
            );
            assert!(matches!(
                interpreter.state.tasks.get(parent).unwrap().state,
                RuntimeTaskState::Waiting
            ));
            parent
        };
        assert_eq!(interpreter.task_result(parent), None);
        interpreter
            .settle_task(pending, Ok(RuntimeValue::Integer(5)))
            .unwrap();
        assert_eq!(
            interpreter.task_result(parent),
            Some(Ok(RuntimeValue::Integer(40)))
        );
    }

    #[test]
    fn closure_allocation_safepoint_keeps_live_closure_and_capture_cell_rooted() {
        crate::isolate_test!(
            closure_allocation_safepoint_keeps_live_closure_and_capture_cell_rooted,
            __isolated_body_closure_allocation_safepoint_keeps_live_closure_and_capture_cell_rooted
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_closure_allocation_safepoint_keeps_live_closure_and_capture_cell_rooted() {
        let tree = TempTree::new();
        let session = tree.checked(
            "func main() -> int { var total: int = 0; let first: () -> int = () => { total = total + 1; return total; }; let second: () -> int = () => 0; return first(); }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let entry = cfg.modules[0].functions[0].declaration.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        interpreter.state.next_heap_collection_at = 3;

        assert_eq!(
            interpreter.run_entry(entry, Vec::new()).unwrap(),
            RuntimeValue::Integer(1)
        );
    }

    #[test]
    fn method_call_safepoint_keeps_caller_closure_rooted() {
        crate::isolate_test!(
            method_call_safepoint_keeps_caller_closure_rooted,
            __isolated_body_method_call_safepoint_keeps_caller_closure_rooted
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_method_call_safepoint_keeps_caller_closure_rooted() {
        let tree = TempTree::new();
        let session = tree.checked(
            r#"
struct Counter { value: int }
impl Counter {
    func read() -> int {
        let value = self.value
        let readValue: () -> int = () => value
        return readValue()
    }
}
func main() -> int {
    let base = 40
    let readBase: () -> int = () => base
    let counter = Counter { value: 2 }
    let value = counter.read()
    return readBase() + value
}
"#,
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let entry = cfg.modules[0].functions.iter()
            .find(|function| function.method.is_none())
            .and_then(|function| function.declaration)
            .unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        interpreter.state.next_heap_collection_at = 2;

        assert_eq!(
            interpreter.run_entry(entry, Vec::new()).unwrap(),
            RuntimeValue::Integer(42)
        );
        assert_eq!(interpreter.state.runtime_heap_collections, 1);
    }

    #[test]
    fn closures_created_in_different_loop_iterations_keep_each_value() {
        crate::isolate_test!(
            closures_created_in_different_loop_iterations_keep_each_value,
            __isolated_body_closures_created_in_different_loop_iterations_keep_each_value
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_closures_created_in_different_loop_iterations_keep_each_value() {
        let tree = TempTree::new();
        let session = tree.checked(
            "func main() -> int { var first: () -> int = () => 0; var second: () -> int = () => 0; var index: int = 0; for item in [10, 20] { if (index == 0) { first = () => item; } else { second = () => item; } index = index + 1; } return first() + second(); }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let entry = cfg.modules[0].functions[0].declaration.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        assert_eq!(
            interpreter.run_entry(entry, Vec::new()).unwrap(),
            RuntimeValue::Integer(30)
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_closure_handles_preserve_checked_value_captures_under_collection() {
        crate::isolate_test!(
            native_closure_handles_preserve_checked_value_captures_under_collection,
            __isolated_body_native_closure_handles_preserve_checked_value_captures_under_collection
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_closure_handles_preserve_checked_value_captures_under_collection() {
        let tree = TempTree::new();
        let session = tree.checked(
            "func main() -> int { let base: int = 40; let handler: (int) -> int = (delta: int) => base + delta; return 42; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let code = cfg
            .modules
            .iter()
            .flat_map(|module| &module.closures)
            .find_map(|closure| closure.closure_code)
            .unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        assert_eq!(
            interpreter.state.allocate_closure(
                cfg.types(),
                code,
                vec![RuntimeValue::Boolean(true)],
                code.module,
                code.span,
            ),
            Err(RuntimeError::at(
                code.module,
                code.span,
                RuntimeErrorKind::InvalidControlFlow,
            ))
        );
        let closure = interpreter
            .state
            .allocate_closure(
                cfg.types(),
                code,
                vec![RuntimeValue::Integer(40)],
                code.module,
                code.span,
            )
            .unwrap();
        let RuntimeValue::Closure(heap_handle) = closure else {
            panic!("checked closure allocation must return the owner's closure value");
        };
        let handle = interpreter.state.native_values.insert(closure).unwrap();
        assert!(matches!(
            interpreter.state.heap.get(heap_handle),
            Ok(RuntimeHeapObject::Closure { code: stored_code, captures })
                if *stored_code == code
                    && captures
                        == &RuntimeClosureCaptures::Interpreter(vec![RuntimeValue::Integer(40)])
        ));

        interpreter.state.begin_native_safepoint(vec![handle]);
        assert_eq!(interpreter.collect_unreachable_runtime(), Ok((0, 0)));
        interpreter.state.end_native_safepoint().unwrap();
        assert_eq!(interpreter.collect_unreachable_runtime(), Ok((0, 1)));
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_closure_array_captures_materialize_once_and_remain_rooted() {
        crate::isolate_test!(
            native_closure_array_captures_materialize_once_and_remain_rooted,
            __isolated_body_native_closure_array_captures_materialize_once_and_remain_rooted
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_closure_array_captures_materialize_once_and_remain_rooted() {
        let tree = TempTree::new();
        let session = tree.checked(
            "func main() -> int { let values: [int] = [4, 5]; let reader: (int) -> int = (delta: int) => values[0] + delta; return reader(1); }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let closure =
            cfg.modules
                .iter()
                .flat_map(|module| &module.closures)
                .find(|closure| {
                    closure.captures.iter().any(|capture| {
                        matches!(cfg.types().get(capture.ty), Ok(TypeKind::Array(_)))
                    })
                })
                .expect("closure target captures a typed array");
        let code = closure.closure_code.expect("closure code is registered");
        let captures = closure
            .captures
            .iter()
            .map(|capture| match cfg.types().get(capture.ty) {
                Ok(TypeKind::Array(element))
                    if matches!(
                        cfg.types().get(*element),
                        Ok(TypeKind::Builtin(BuiltinType::Int))
                    ) =>
                {
                    RuntimeValue::Array(Arc::new(vec![
                        RuntimeValue::Integer(4),
                        RuntimeValue::Integer(5),
                    ]))
                }
                _ => panic!("test closure has an unexpected capture type"),
            })
            .collect();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let array_type = closure.captures[0].ty;
        let Ok(TypeKind::Array(element_type)) = cfg.types().get(array_type) else {
            panic!("test closure capture is not an array");
        };
        let mut native_type_tags = vec![None; cfg.types().len()];
        native_type_tags[array_type.index() as usize] =
            Some(crate::native_abi::VJ_VALUE_HEAP_HANDLE);
        native_type_tags[element_type.index() as usize] = Some(crate::native_abi::VJ_VALUE_INT);
        interpreter.state.set_native_type_facts(
            cfg.types().arena_id(),
            native_type_tags,
            vec![None; cfg.types().len()],
        );
        let closure_value = interpreter
            .state
            .allocate_closure(cfg.types(), code, captures, code.module, code.span)
            .unwrap();
        let RuntimeValue::Closure(heap_handle) = closure_value.clone() else {
            panic!("closure allocation returns a closure value");
        };
        let native_closure = interpreter
            .state
            .native_values
            .insert(closure_value)
            .unwrap();
        let live_before_capture_conversion = interpreter.state.native_values.live_len();

        let first = interpreter
            .state
            .native_closure_captures(native_closure, code, &cfg)
            .unwrap();
        let live_after_first_conversion = interpreter.state.native_values.live_len();
        let second = interpreter
            .state
            .native_closure_captures(native_closure, code, &cfg)
            .unwrap();

        assert_eq!(first.as_ref(), second.as_ref());
        assert_eq!(
            live_after_first_conversion,
            live_before_capture_conversion + 1
        );
        assert_eq!(
            interpreter.state.native_values.live_len(),
            live_after_first_conversion
        );
        assert!(matches!(
            interpreter.state.heap.get(heap_handle),
            Ok(RuntimeHeapObject::Closure {
                code: stored_code,
                captures: RuntimeClosureCaptures::Native(_),
            }) if *stored_code == code
        ));
        assert_eq!(
            interpreter.state.native_values.get(first[0]),
            Ok(&RuntimeValue::Array(Arc::new(vec![
                RuntimeValue::Integer(4),
                RuntimeValue::Integer(5),
            ])))
        );

        interpreter
            .state
            .begin_native_safepoint(vec![native_closure]);
        assert_eq!(interpreter.collect_unreachable_runtime(), Ok((0, 0)));
        interpreter.state.end_native_safepoint().unwrap();
        assert_eq!(interpreter.collect_unreachable_runtime(), Ok((0, 1)));
        assert_eq!(
            interpreter.state.native_values.get(first[0]),
            Err(crate::native_values::NativeValueError::StaleOrInvalidHandle)
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_closure_owned_captures_survive_and_release_with_the_closure() {
        crate::isolate_test!(
            native_closure_owned_captures_survive_and_release_with_the_closure,
            __isolated_body_native_closure_owned_captures_survive_and_release_with_the_closure
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_closure_owned_captures_survive_and_release_with_the_closure() {
        let tree = TempTree::new();
        let session = tree.checked(
            "func main() -> int { let base: string = \"captured\"; let callback: (int) -> string = (delta: int) => base; return 1; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let code = cfg.modules[0].closures[0].closure_code.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let captured = interpreter
            .state
            .native_values
            .insert(RuntimeValue::String(Arc::from("captured")))
            .unwrap();
        let unqualified_capture = crate::native_abi::VjValue {
            auxiliary: 0,
            ..captured
        };
        let closure = interpreter
            .state
            .create_native_closure(
                cfg.types(),
                code,
                vec![unqualified_capture],
                code.module,
                code.span,
            )
            .unwrap();

        interpreter.state.begin_native_safepoint(vec![closure]);
        assert_eq!(interpreter.collect_unreachable_runtime(), Ok((0, 0)));
        assert_eq!(
            interpreter.state.native_values.get(captured),
            Ok(&RuntimeValue::String(Arc::from("captured")))
        );

        interpreter.state.end_native_safepoint().unwrap();
        let (_, reclaimed_heap) = interpreter.collect_unreachable_runtime().unwrap();
        assert_eq!(reclaimed_heap, 1);
        assert_eq!(
            interpreter.state.native_values.get(captured),
            Err(crate::native_values::NativeValueError::StaleOrInvalidHandle)
        );
        assert_eq!(
            interpreter.state.native_values.get(closure),
            Err(crate::native_values::NativeValueError::StaleOrInvalidHandle)
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_nested_closure_capture_remains_reachable_through_outer_root() {
        crate::isolate_test!(
            native_nested_closure_capture_remains_reachable_through_outer_root,
            __isolated_body_native_nested_closure_capture_remains_reachable_through_outer_root
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_nested_closure_capture_remains_reachable_through_outer_root() {
        let tree = TempTree::new();
        let session = tree.checked(
            "func main() -> int { let base: int = 1; let inner: func(int) -> int = (value: int) => base + value; let outer: func(int) -> int = (value: int) => inner(value); return 0; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let mut inner_code = None;
        let mut outer_code = None;
        for function in cfg.modules.iter().flat_map(|module| &module.closures) {
            let Some(code) = function.closure_code else {
                continue;
            };
            let Some(capture) = function.captures.first() else {
                continue;
            };
            match cfg.types().get(capture.ty) {
                Ok(TypeKind::Builtin(BuiltinType::Int)) => inner_code = Some(code),
                Ok(TypeKind::Function { .. }) => outer_code = Some(code),
                _ => {}
            }
        }
        let inner_code = inner_code.expect("inner closure captures its integer environment");
        let outer_code = outer_code.expect("outer closure captures the inner callable");
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        let inner = interpreter
            .state
            .allocate_closure(
                cfg.types(),
                inner_code,
                vec![RuntimeValue::Integer(1)],
                inner_code.module,
                inner_code.span,
            )
            .unwrap();
        let RuntimeValue::Closure(inner_handle) = inner else {
            panic!("inner closure allocation must return a closure value");
        };
        let outer = interpreter
            .state
            .allocate_closure(
                cfg.types(),
                outer_code,
                vec![RuntimeValue::Closure(inner_handle)],
                outer_code.module,
                outer_code.span,
            )
            .unwrap();
        let RuntimeValue::Closure(outer_handle) = outer else {
            panic!("outer closure allocation must return a closure value");
        };
        let native_root = interpreter
            .state
            .native_values
            .insert(outer.clone())
            .unwrap();
        let garbage = interpreter
            .state
            .allocate_closure(
                cfg.types(),
                inner_code,
                vec![RuntimeValue::Integer(9)],
                inner_code.module,
                inner_code.span,
            )
            .unwrap();
        let RuntimeValue::Closure(garbage_handle) = garbage else {
            panic!("garbage closure allocation must return a closure value");
        };

        interpreter.state.begin_native_safepoint(vec![native_root]);
        assert_eq!(interpreter.collect_unreachable_runtime(), Ok((0, 1)));
        assert!(interpreter.state.heap.get(outer_handle).is_ok());
        assert!(interpreter.state.heap.get(inner_handle).is_ok());
        assert!(interpreter.state.heap.get(garbage_handle).is_err());
        assert_eq!(
            interpreter.invoke_closure_value(&outer, vec![RuntimeValue::Integer(41)]),
            Ok(RuntimeValue::Integer(42))
        );
        interpreter.state.end_native_safepoint().unwrap();
        assert_eq!(interpreter.collect_unreachable_runtime(), Ok((0, 2)));
        assert!(interpreter.state.heap.get(outer_handle).is_err());
        assert!(interpreter.state.heap.get(inner_handle).is_err());
    }

    #[test]
    fn host_retained_closure_survives_collection_and_runs_on_its_owner() {
        crate::isolate_test!(
            host_retained_closure_survives_collection_and_runs_on_its_owner,
            __isolated_body_host_retained_closure_survives_collection_and_runs_on_its_owner
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_host_retained_closure_survives_collection_and_runs_on_its_owner() {
        let tree = TempTree::new();
        let session = tree.checked(
            "func main() -> (int) -> int { var total: int = 0; return (delta: int) => { total = total + delta; return total; }; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let entry = cfg.modules[0].functions[0].declaration.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let closure = interpreter.run_entry(entry, Vec::new()).unwrap();
        interpreter.retain_closure(&closure).unwrap();
        interpreter.retain_closure(&closure).unwrap();

        assert_eq!(interpreter.collect_unreachable_runtime(), Ok((0, 0)));
        assert_eq!(
            interpreter
                .invoke_closure_value(&closure, vec![RuntimeValue::Boolean(true)])
                .unwrap_err()
                .kind,
            RuntimeErrorKind::ArgumentTypeMismatch
        );
        assert_eq!(
            interpreter
                .invoke_closure_value(&closure, vec![RuntimeValue::Integer(1)])
                .unwrap(),
            RuntimeValue::Integer(1)
        );
        interpreter.release_closure(&closure).unwrap();
        assert_eq!(interpreter.collect_unreachable_runtime(), Ok((0, 0)));
        assert_eq!(
            interpreter
                .invoke_closure_value(&closure, vec![RuntimeValue::Integer(2)])
                .unwrap(),
            RuntimeValue::Integer(3)
        );
        interpreter.release_closure(&closure).unwrap();
        assert_eq!(interpreter.collect_unreachable_runtime(), Ok((0, 2)));
        assert_eq!(
            interpreter
                .invoke_closure_value(&closure, vec![RuntimeValue::Integer(1)])
                .unwrap_err()
                .kind,
            RuntimeErrorKind::InvalidHeapHandle
        );
        assert_eq!(
            interpreter.release_closure(&closure).unwrap_err().kind,
            RuntimeErrorKind::ClosureNotExternallyRooted
        );
    }

    #[test]
    fn retained_async_closure_publishes_to_shared_capture_after_pending_await() {
        crate::isolate_test!(
            retained_async_closure_publishes_to_shared_capture_after_pending_await,
            __isolated_body_retained_async_closure_publishes_to_shared_capture_after_pending_await
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_retained_async_closure_publishes_to_shared_capture_after_pending_await() {
        let tree = TempTree::new();
        let session = tree.checked(
            r#"
            struct Snapshot { revision: int, body: string }
            func main() -> func(Task<int>) -> Task<string> {
                mut snapshot = Snapshot { revision: 0, body: "" }
                return async (revisionTask: Task<int>) => {
                    if snapshot.revision == 1 { return snapshot.body; }
                    let revision = await revisionTask
                    snapshot = Snapshot { revision: revision, body: "cached" }
                    return "published"
                }
            }
            "#,
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let module = &cfg.modules[0];
        let entry = module.functions[0].declaration.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();
        let closure = interpreter.run_entry(entry, Vec::new()).unwrap();
        interpreter.retain_closure(&closure).unwrap();
        let pending = interpreter
            .create_pending_task(awaited_result_type(&cfg, &module.closures[0]))
            .unwrap();

        let RuntimeValue::Task(first) = interpreter
            .invoke_closure_value(&closure, vec![RuntimeValue::Task(pending)])
            .unwrap()
        else {
            panic!("async closures return task handles");
        };
        assert_eq!(interpreter.task_result(first), None);
        interpreter
            .settle_task(pending, Ok(RuntimeValue::Integer(1)))
            .unwrap();
        assert_eq!(
            interpreter.task_result(first),
            Some(Ok(RuntimeValue::String(Arc::from("published"))))
        );

        let RuntimeValue::Task(second) = interpreter
            .invoke_closure_value(&closure, vec![RuntimeValue::Task(pending)])
            .unwrap()
        else {
            panic!("async closures return task handles");
        };
        assert_eq!(
            interpreter.task_result(second),
            Some(Ok(RuntimeValue::String(Arc::from("cached"))))
        );
        interpreter.release_closure(&closure).unwrap();
    }

    #[test]
    fn host_callback_can_root_a_route_closure_during_registration() {
        crate::isolate_test!(
            host_callback_can_root_a_route_closure_during_registration,
            __isolated_body_host_callback_can_root_a_route_closure_during_registration
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_host_callback_can_root_a_route_closure_during_registration() {
        use crate::types::{ExternalFunctionSignature, ExternalType};

        struct RouterHost {
            callback: Arc<std::sync::Mutex<Option<RuntimeValue>>>,
        }

        impl HostFunctions for RouterHost {
            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                host_context: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                if !matches!(function, ResolvedValue::Prelude(_)) {
                    return Err("unexpected route registration function".to_owned());
                }
                let [callback @ RuntimeValue::Closure(_)] = arguments else {
                    return Err("route registration requires a closure".to_owned());
                };
                host_context.retain_closure(callback).map_err(|error| {
                    format!("could not retain route callback: {:?}", error.kind)
                })?;
                *self.callback.lock().unwrap() = Some(callback.clone());
                Ok(RuntimeValue::Null)
            }
        }

        let tree = TempTree::new();
        let session = tree.checked(
            "func main() -> void { let delta = 1; register((value: int) => value + delta); }\n",
        );
        let signature = ExternalFunctionSignature {
            parameters: vec![ExternalType::Function(
                vec![ExternalType::Builtin(BuiltinType::Int)],
                Box::new(ExternalType::Builtin(BuiltinType::Int)),
            )],
            result: ExternalType::Builtin(BuiltinType::Void),
        };
        let prelude = PreludeSymbols::from_functions([("register", signature)]).unwrap();
        let checked = CheckedProgram::check(&session, &prelude).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let entry = cfg.modules[0].functions[0].declaration.unwrap();
        let callback_storage = Arc::new(std::sync::Mutex::new(None));
        let mut host = RouterHost {
            callback: callback_storage.clone(),
        };
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        assert_eq!(
            interpreter.run_entry(entry, Vec::new()).unwrap(),
            RuntimeValue::Null
        );
        let callback = callback_storage.lock().unwrap().as_ref().unwrap().clone();
        assert_eq!(interpreter.collect_unreachable_runtime(), Ok((0, 0)));
        let handle = HostCallbackHandle(0);
        interpreter.state.callbacks.insert(handle, callback.clone());
        let scope = interpreter.create_cancellation_scope();
        assert_eq!(
            interpreter
                .invoke_host_callback(&scope, handle, vec![HostValue::Integer(41)])
                .unwrap(),
            RuntimeValue::Integer(42)
        );
        interpreter.state.callbacks.remove(&handle);
        assert_eq!(
            interpreter
                .invoke_closure_value(&callback, vec![RuntimeValue::Integer(41)])
                .unwrap(),
            RuntimeValue::Integer(42)
        );
        interpreter.release_closure(&callback).unwrap();
        assert_eq!(interpreter.collect_unreachable_runtime(), Ok((0, 1)));
    }

    #[test]
    fn runtime_collector_preserves_and_reclaims_closure_cell_cycles() {
        crate::isolate_test!(
            runtime_collector_preserves_and_reclaims_closure_cell_cycles,
            __isolated_body_runtime_collector_preserves_and_reclaims_closure_cell_cycles
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_runtime_collector_preserves_and_reclaims_closure_cell_cycles() {
        let tree = TempTree::new();
        let session = tree.checked(
            "func make(root: int) -> (int) -> int { return (delta: int) => root + delta; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let closure_code = cfg.modules[0].closures[0].closure_code.unwrap();
        let root = cfg.modules[0].functions[0].declaration.unwrap();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&cfg, &mut host).unwrap();

        let cell = interpreter
            .state
            .heap
            .allocate(RuntimeHeapObject::Cell(RuntimeValue::Null))
            .unwrap();
        let closure = interpreter
            .state
            .heap
            .allocate(RuntimeHeapObject::Closure {
                code: closure_code,
                captures: RuntimeClosureCaptures::Interpreter(vec![RuntimeValue::Cell(cell)]),
            })
            .unwrap();
        *interpreter.state.heap.get_mut(cell).unwrap() =
            RuntimeHeapObject::Cell(RuntimeValue::Closure(closure));
        interpreter
            .state
            .globals
            .insert(root, RuntimeValue::Closure(closure));

        assert_eq!(interpreter.collect_unreachable_runtime(), Ok((0, 0)));
        interpreter.state.globals.remove(&root);
        assert_eq!(interpreter.collect_unreachable_runtime(), Ok((0, 2)));
        assert_eq!(
            interpreter.state.heap.get(closure),
            Err(HeapError::ForeignOrStaleHandle)
        );
        assert_eq!(
            interpreter.state.heap.get(cell),
            Err(HeapError::ForeignOrStaleHandle)
        );
    }
}
