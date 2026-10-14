//! Compile-time-selected execution backends for a checked typed CFG.
//!
//! Frontend work, static checking, and CFG lowering stay in the driver. A
//! backend receives only the validated executable representation and creates
//! a session that owns the selected runtime execution path.

use crate::cfg_ir::TypedCfgProgram;
use crate::execution::{HostFunctions, RuntimeError, RuntimeValue};
use crate::semantic::DeclarationId;

/// A running engine owns one application execution from entry through host
/// events and callback completion. Keeping this lifetime explicit lets native
/// engines retain compiled code and runtime continuations across callbacks.
pub(crate) trait ExecutionSession {
    fn run_application(
        &mut self,
        entry: DeclarationId,
        complete_async_entry: bool,
    ) -> Result<RuntimeValue, RuntimeError>;
}

/// A backend creates the session that owns the complete application run.
/// Backend selection is compile-time; the returned session is the runtime
/// owner for that selected strategy.
#[cfg(any(
    feature = "solution-specialized-interpreter",
    feature = "solution-native-baseline"
))]
pub(crate) trait ExecutionBackend {
    type Session<'program, 'host>: ExecutionSession
    where
        'program: 'host;

    fn create_session<'program, 'host>(
        &mut self,
        program: &'program TypedCfgProgram<'program>,
        host: &'host mut dyn HostFunctions,
    ) -> Result<Self::Session<'program, 'host>, RuntimeError>
    where
        'program: 'host;
}

#[cfg(feature = "solution-specialized-interpreter")]
pub(crate) fn execute_entry(
    program: &TypedCfgProgram<'_>,
    entry: DeclarationId,
    host: &mut dyn HostFunctions,
    complete_async_entry: bool,
) -> Result<RuntimeValue, RuntimeError> {
    let mut backend = SpecializedInterpreterBackend;
    let mut session = backend.create_session(program, host)?;
    session.run_application(entry, complete_async_entry)
}

#[cfg(feature = "solution-native-baseline")]
pub(crate) fn execute_entry(
    program: &TypedCfgProgram<'_>,
    entry: DeclarationId,
    host: &mut dyn HostFunctions,
    complete_async_entry: bool,
) -> Result<RuntimeValue, RuntimeError> {
    let mut backend = crate::native_baseline::NativeBaselineBackend;
    let mut session = backend.create_session(program, host)?;
    session.run_application(entry, complete_async_entry)
}

#[cfg(feature = "solution-tiered-jit")]
pub(crate) fn execute_entry(
    program: &TypedCfgProgram<'_>,
    entry: DeclarationId,
    host: &mut dyn HostFunctions,
    complete_async_entry: bool,
) -> Result<RuntimeValue, RuntimeError> {
    let mut session = InterpreterSession::new(program, host)?;
    session.run_application(entry, complete_async_entry)
}

#[cfg(any(
    feature = "solution-specialized-interpreter",
    feature = "solution-tiered-jit"
))]
struct InterpreterSession<'program, 'host> {
    interpreter: crate::execution::Interpreter<'program, 'host>,
}

#[cfg(any(
    feature = "solution-specialized-interpreter",
    feature = "solution-tiered-jit"
))]
impl<'program, 'host> InterpreterSession<'program, 'host> {
    fn new(
        program: &'program TypedCfgProgram<'program>,
        host: &'host mut dyn HostFunctions,
    ) -> Result<Self, RuntimeError> {
        Ok(Self {
            interpreter: crate::execution::Interpreter::new(program, host)?,
        })
    }
}

#[cfg(any(
    feature = "solution-specialized-interpreter",
    feature = "solution-tiered-jit"
))]
impl ExecutionSession for InterpreterSession<'_, '_> {
    fn run_application(
        &mut self,
        entry: DeclarationId,
        complete_async_entry: bool,
    ) -> Result<RuntimeValue, RuntimeError> {
        if complete_async_entry {
            self.interpreter.run_entry_to_completion(entry, Vec::new())
        } else {
            self.interpreter.run_entry(entry, Vec::new())
        }
    }
}

#[cfg(feature = "solution-specialized-interpreter")]
struct SpecializedInterpreterBackend;

#[cfg(feature = "solution-specialized-interpreter")]
impl ExecutionBackend for SpecializedInterpreterBackend {
    type Session<'program, 'host>
        = InterpreterSession<'program, 'host>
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
        InterpreterSession::new(program, host)
    }
}
