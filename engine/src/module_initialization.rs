//! Deterministic module evaluation order for an acyclic static import graph.
//!
//! Source modules execute once after their imported source modules, in
//! dependency-first order. Imports within a module break ties in source order.
//! Host modules provide declarations only and have no source initializer.

use crate::module_graph::{ImportTarget, ModuleGraph, ModuleId};
use crate::semantic::{SemanticDiagnostic, SemanticDiagnosticCode};

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct ModuleInitializationPlan {
    /// Modules in execution order. A module appears exactly once.
    pub modules: Vec<ModuleId>,
}

#[derive(Clone, Copy)]
struct Frame {
    module: ModuleId,
    next_import: usize,
}

/// Compute dependency-first source evaluation order and reject import cycles.
/// The traversal is iterative so deeply nested module graphs do not consume
/// the host call stack.
pub fn plan_module_initialization(
    graph: &ModuleGraph,
) -> Result<ModuleInitializationPlan, Vec<SemanticDiagnostic>> {
    if graph.modules().is_empty() || graph.module(graph.entry()).is_none() {
        return Err(vec![SemanticDiagnostic {
            path: Default::default(),
            byte_offset: 0,
            code: SemanticDiagnosticCode::InvalidSemanticInput,
            message: "module initialization requires a valid non-empty source graph".to_owned(),
        }]);
    }

    // 0 = unseen, 1 = active on the DFS path, 2 = fully ordered.
    let mut states = vec![0_u8; graph.modules().len()];
    let mut order = Vec::with_capacity(graph.modules().len());
    let mut active = Vec::<ModuleId>::new();
    let mut frames = Vec::<Frame>::new();
    let mut diagnostics = Vec::new();

    for root in graph.modules() {
        if states.get(root.id.index()).copied() != Some(0) {
            continue;
        }
        states[root.id.index()] = 1;
        active.push(root.id);
        frames.push(Frame {
            module: root.id,
            next_import: 0,
        });

        while let Some(frame) = frames.last_mut() {
            let Some(module) = graph.module(frame.module) else {
                diagnostics.push(SemanticDiagnostic {
                    path: Default::default(),
                    byte_offset: 0,
                    code: SemanticDiagnosticCode::InvalidSemanticInput,
                    message: "module initialization references an unknown source module".to_owned(),
                });
                break;
            };

            if frame.next_import < module.imports.len() {
                let import = &module.imports[frame.next_import];
                frame.next_import += 1;
                let ImportTarget::Source(target) = import.target else {
                    continue;
                };
                let Some(target_module) = graph.module(target) else {
                    diagnostics.push(SemanticDiagnostic {
                        path: module.path.clone(),
                        byte_offset: import.byte_offset,
                        code: SemanticDiagnosticCode::InvalidSemanticInput,
                        message: "module import references an unknown source module".to_owned(),
                    });
                    continue;
                };
                match states.get(target.index()).copied() {
                    Some(0) => {
                        states[target.index()] = 1;
                        active.push(target);
                        frames.push(Frame {
                            module: target,
                            next_import: 0,
                        });
                    }
                    Some(1) => {
                        let cycle_start = active
                            .iter()
                            .position(|module| *module == target)
                            .unwrap_or(0);
                        let mut cycle = active[cycle_start..]
                            .iter()
                            .filter_map(|id| graph.module(*id))
                            .map(|module| module.path.display().to_string())
                            .collect::<Vec<_>>();
                        cycle.push(target_module.path.display().to_string());
                        diagnostics.push(SemanticDiagnostic {
                            path: module.path.clone(),
                            byte_offset: import.byte_offset,
                            code: SemanticDiagnosticCode::ModuleImportCycle,
                            message: format!("static module import cycle: {}", cycle.join(" -> ")),
                        });
                    }
                    Some(2) => {}
                    _ => diagnostics.push(SemanticDiagnostic {
                        path: module.path.clone(),
                        byte_offset: import.byte_offset,
                        code: SemanticDiagnosticCode::InvalidSemanticInput,
                        message: "module import index is outside the source graph".to_owned(),
                    }),
                }
            } else {
                let completed = frames.pop().expect("active frame exists");
                let popped = active.pop();
                if popped != Some(completed.module) {
                    diagnostics.push(SemanticDiagnostic {
                        path: module.path.clone(),
                        byte_offset: 0,
                        code: SemanticDiagnosticCode::InvalidSemanticInput,
                        message: "module initialization traversal stack is inconsistent".to_owned(),
                    });
                    break;
                }
                states[completed.module.index()] = 2;
                order.push(completed.module);
            }
        }
        if !diagnostics.is_empty() {
            break;
        }
    }

    if diagnostics.is_empty() {
        Ok(ModuleInitializationPlan { modules: order })
    } else {
        diagnostics.sort_by(|left, right| {
            left.path
                .cmp(&right.path)
                .then_with(|| left.byte_offset.cmp(&right.byte_offset))
                .then_with(|| left.code.cmp(&right.code))
                .then_with(|| left.message.cmp(&right.message))
        });
        Err(diagnostics)
    }
}
