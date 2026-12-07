//! Immutable publication boundary between frontend validation and execution.
//!
//! The program borrows its compilation session so source buffers, syntax trees,
//! symbol identities, and semantic type identities remain alive together.
//! Unsupported language forms are diagnostics; they cannot leak through this
//! boundary as partially checked input to a backend.

use crate::body_analysis::{BodyAnalysis, analyze_bodies};
use crate::module_analysis::{ModuleAnalysis, analyze_modules};
use crate::module_graph::{CompilationSession, ModuleGraph, ModuleId};
use crate::semantic::{PreludeSymbols, SemanticDiagnostic};

/// A source graph accepted by every semantic rule implemented by this
/// compiler version. The checker currently rejects language forms whose
/// semantics are not implemented yet.
pub struct CheckedProgram<'session> {
    graph: &'session ModuleGraph,
    modules: ModuleAnalysis<'session>,
    bodies: BodyAnalysis,
}

pub(crate) struct SourceCheckedCfg(crate::cfg_ir::TypedCfgProgram);

impl SourceCheckedCfg {
    pub(crate) fn program(&self) -> &crate::cfg_ir::TypedCfgProgram {
        &self.0
    }
}

impl<'session> CheckedProgram<'session> {
    /// Check the complete reachable graph and publish only after every phase
    /// succeeds. No source initializer or user function runs during checking.
    pub fn check(
        session: &'session CompilationSession,
        prelude: &PreludeSymbols,
    ) -> Result<Self, Vec<SemanticDiagnostic>> {
        let graph = session.graph();
        let mut modules = analyze_modules(graph, prelude)?;
        let bodies = analyze_bodies(graph, &mut modules)?;
        Ok(Self {
            graph,
            modules,
            bodies,
        })
    }

    pub fn graph(&self) -> &ModuleGraph {
        self.graph
    }

    pub fn initialization_order(&self) -> &[ModuleId] {
        &self.modules.initialization.modules
    }

    pub fn module_analysis(&self) -> &ModuleAnalysis<'session> {
        &self.modules
    }

    pub fn body_analysis(&self) -> &BodyAnalysis {
        &self.bodies
    }

    /// Lower checked source bodies to resolved typed HIR without repeating
    /// name resolution or type inference.
    pub fn lower_typed_hir(
        &self,
    ) -> Result<crate::typed_hir::TypedProgram<'_, '_>, crate::typed_hir::TypedHirError> {
        crate::typed_hir::lower_checked_program(self)
    }

    /// Lower checked source through resolved HIR into explicit typed CFG.
    pub fn lower_typed_cfg(
        &self,
    ) -> Result<crate::cfg_ir::TypedCfgProgram, crate::cfg_ir::CfgLoweringError> {
        self.lower_source_cfg().map(|cfg| cfg.0)
    }

    pub(crate) fn lower_source_cfg(
        &self,
    ) -> Result<SourceCheckedCfg, crate::cfg_ir::CfgLoweringError> {
        let hir = self
            .lower_typed_hir()
            .map_err(crate::cfg_ir::CfgLoweringError::from)?;
        let mut cfg = crate::cfg_ir::lower_typed_hir(&hir)?;
        crate::cfg_liveness::annotate_cfg_call_ownership(&mut cfg)
            .map_err(|_| crate::cfg_ir::CfgLoweringError::InvalidCheckedControlFlow)?;
        Ok(SourceCheckedCfg(cfg))
    }
}
