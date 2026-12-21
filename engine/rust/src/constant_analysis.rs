//! Compile-time constant expression validation.
//!
//! Constants are deliberately narrower than module variables: following Go's
//! constant-expression boundary, they contain literals, operators, and
//! references to other constants, but never calls, mutable reads, or I/O. This pass validates purity and dependency order, then evaluates
//! values into the compilation session; expression typing remains owned by
//! body analysis.

use crate::module_graph::{ModuleGraph, ModuleId};
use crate::semantic::{
    DeclarationId, LocalBindingId, ModuleBinding, ModuleNameResolution, ResolvedValue,
    SemanticDiagnostic, SemanticDiagnosticCode,
};
use crate::syntax::{Expr, ExprKind, ItemKind, Span, VariableKind};
use crate::types::{BuiltinType, TypeId, TypeKind as SemanticTypeKind, TypeStore};
use serde::{Deserialize, Serialize};
use std::collections::{HashMap, HashSet};
use std::path::PathBuf;
use std::sync::Arc;

const MAX_CONSTANT_DEPENDENCY_DEPTH: usize = 1024;

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub enum ConstantValue {
    Bool(bool),
    Int(i64),
    Float(u64),
    String(String),
    Array(Arc<[ConstantValue]>),
}

pub(crate) fn is_scalar_constant_type(ty: TypeId, types: &TypeStore) -> bool {
    matches!(
        types.get(ty),
        Ok(SemanticTypeKind::Builtin(
            BuiltinType::Bool | BuiltinType::Int | BuiltinType::Float | BuiltinType::String
        ))
    )
}

fn is_module_constant_type(ty: TypeId, types: &TypeStore) -> bool {
    match types.get(ty) {
        Ok(SemanticTypeKind::Array(element)) => is_module_constant_type(*element, types),
        _ => is_scalar_constant_type(ty, types),
    }
}

pub(crate) fn constant_matches_type(value: &ConstantValue, ty: TypeId, types: &TypeStore) -> bool {
    match (value, types.get(ty)) {
        (ConstantValue::Bool(_), Ok(SemanticTypeKind::Builtin(BuiltinType::Bool)))
        | (ConstantValue::Int(_), Ok(SemanticTypeKind::Builtin(BuiltinType::Int)))
        | (ConstantValue::String(_), Ok(SemanticTypeKind::Builtin(BuiltinType::String))) => true,
        (ConstantValue::Float(bits), Ok(SemanticTypeKind::Builtin(BuiltinType::Float))) => f64::from_bits(*bits).is_finite(),
        (ConstantValue::Array(values), Ok(SemanticTypeKind::Array(element))) => {
            is_module_constant_type(*element, types)
                && values.iter().all(|value| constant_matches_type(value, *element, types))
        }
        _ => false,
    }
}

pub(crate) fn inferred_constant_type(value: &ConstantValue, types: &mut TypeStore) -> Option<TypeId> {
    let kind = match value {
        ConstantValue::Bool(_) => SemanticTypeKind::Builtin(BuiltinType::Bool),
        ConstantValue::Int(_) => SemanticTypeKind::Builtin(BuiltinType::Int),
        ConstantValue::Float(_) => SemanticTypeKind::Builtin(BuiltinType::Float),
        ConstantValue::String(_) => SemanticTypeKind::Builtin(BuiltinType::String),
        ConstantValue::Array(values) => {
            let (first, rest) = values.split_first()?;
            let element = inferred_constant_type(first, types)?;
            for value in rest {
                if inferred_constant_type(value, types)? != element {
                    return None;
                }
            }
            SemanticTypeKind::Array(element)
        }
    };
    types.intern(kind).ok()
}

#[derive(Clone, Debug, Eq, PartialEq)]
struct ConstantDependency {
    target: DeclarationId,
    span: Span,
}

/// Require every module constant to have a compile-time expression and an
/// acyclic dependency graph. This validation applies to all reachable modules.
pub fn validate_constants(
    graph: &ModuleGraph,
    names: &[ModuleNameResolution],
    module_values: &HashMap<DeclarationId, TypeId>,
    types: &TypeStore,
) -> Result<HashMap<DeclarationId, ConstantValue>, Vec<SemanticDiagnostic>> {
    if names.len() != graph.modules().len()
        || graph.modules().iter().any(|module| {
            names
                .get(module.id.index())
                .is_none_or(|resolution| resolution.module != module.id)
        })
    {
        return Err(vec![diagnostic(
            graph,
            graph.modules().first().map(|module| module.id),
            0,
            SemanticDiagnosticCode::InvalidSemanticInput,
            "constant-analysis inputs do not match the source graph",
        )]);
    }

    let constants = graph
        .modules()
        .iter()
        .flat_map(|module| {
            module
                .syntax
                .items
                .iter()
                .enumerate()
                .filter_map(move |(item_index, item)| {
                    matches!(&item.kind, ItemKind::Variable(variable) if variable.kind == VariableKind::Constant)
                        .then_some(DeclarationId { module: module.id, item_index })
                })
        })
        .collect::<HashSet<_>>();

    let mut diagnostics = Vec::new();
    let mut dependencies = HashMap::<DeclarationId, Vec<ConstantDependency>>::new();
    for declaration in sorted_declarations(&constants) {
        let module = &graph.modules()[declaration.module.index()];
        let item = &module.syntax.items[declaration.item_index];
        let ItemKind::Variable(variable) = &item.kind else {
            continue;
        };

        let Some(initializer) = &variable.initializer else {
            diagnostics.push(diagnostic(
                graph,
                Some(declaration.module),
                variable.name.span.start,
                SemanticDiagnosticCode::UnsupportedTypeRule,
                "a constant requires a compile-time initializer",
            ));
            continue;
        };
        if module_values.get(&declaration).is_some_and(|ty| !is_module_constant_type(*ty, types)) {
            diagnostics.push(diagnostic(
                graph,
                Some(declaration.module),
                variable.name.span.start,
                SemanticDiagnosticCode::UnsupportedTypeRule,
                "module constants require scalar values or arrays of scalar values",
            ));
            continue;
        }

        let mut edges = Vec::new();
        if let Err(span) = inspect_constant_expression(
            initializer,
            &names[declaration.module.index()],
            graph,
            &constants,
            &mut edges,
        ) {
            diagnostics.push(diagnostic(
                graph,
                Some(declaration.module),
                span.start,
                SemanticDiagnosticCode::UnsupportedTypeRule,
                "constant initializer is not a compile-time constant expression",
            ));
        }
        edges.sort_by_key(|edge| (edge.target.module, edge.target.item_index, edge.span.start));
        edges.dedup_by_key(|edge| (edge.target, edge.span));
        dependencies.insert(declaration, edges);
    }

    let mut state = HashMap::<DeclarationId, u8>::new();
    let mut cycle_edges = HashSet::new();
    for declaration in sorted_declarations(&constants) {
        if state.get(&declaration).copied().unwrap_or(0) == 0 {
            visit_constant(
                declaration,
                graph,
                &dependencies,
                &mut state,
                &mut cycle_edges,
                &mut diagnostics,
                0,
            );
        }
    }

    if diagnostics.is_empty() {
        let mut values = HashMap::new();
        let mut evaluation_state = HashSet::new();
        for declaration in sorted_declarations(&constants) {
            if let Err(span) = evaluate_declaration(
                declaration,
                graph,
                names,
                &constants,
                &mut values,
                &mut evaluation_state,
                0,
            ) {
                diagnostics.push(diagnostic(
                    graph,
                    Some(declaration.module),
                    span.start,
                    SemanticDiagnosticCode::UnsupportedTypeRule,
                    "constant expression cannot be evaluated safely",
                ));
            }
        }
        if diagnostics.is_empty() {
            Ok(values)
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

fn inspect_constant_expression(
    expression: &Expr,
    names: &ModuleNameResolution,
    graph: &ModuleGraph,
    constants: &HashSet<DeclarationId>,
    dependencies: &mut Vec<ConstantDependency>,
) -> Result<(), Span> {
    match &expression.kind {
        ExprKind::Number { .. } | ExprKind::String(_) | ExprKind::Bool(_) => Ok(()),
        ExprKind::Array(elements) => elements.iter().try_for_each(|element| {
            inspect_constant_expression(element, names, graph, constants, dependencies)
        }),
        ExprKind::Name(name) => {
            let resolved = names.references.get(&name.span).copied().ok_or(name.span)?;
            record_constant_reference(resolved, name.span, graph, constants, dependencies)
        }
        ExprKind::Member {
            name,
            optional: false,
            ..
        } => {
            let resolved = names
                .member_references
                .get(&name.span)
                .copied()
                .ok_or(name.span)?;
            record_constant_reference(resolved, name.span, graph, constants, dependencies)
        }
        ExprKind::Group(inner) => {
            inspect_constant_expression(inner, names, graph, constants, dependencies)
        }
        ExprKind::Unary {
            operator, operand, ..
        } if matches!(operator.as_str(), "+" | "-" | "!" | "~") => {
            inspect_constant_expression(operand, names, graph, constants, dependencies)
        }
        ExprKind::Binary {
            operator,
            left,
            right,
        } if matches!(
            operator.as_str(),
            "+" | "-"
                | "*"
                | "/"
                | "%"
                | "**"
                | "&&"
                | "||"
                | "=="
                | "!="
                | "<"
                | ">"
                | "<="
                | ">="
        ) =>
        {
            inspect_constant_expression(left, names, graph, constants, dependencies)?;
            inspect_constant_expression(right, names, graph, constants, dependencies)
        }
        _ => Err(expression.span),
    }
}

fn evaluate_declaration(
    declaration: DeclarationId,
    graph: &ModuleGraph,
    names: &[ModuleNameResolution],
    constants: &HashSet<DeclarationId>,
    values: &mut HashMap<DeclarationId, ConstantValue>,
    active: &mut HashSet<DeclarationId>,
    depth: usize,
) -> Result<ConstantValue, Span> {
    if let Some(value) = values.get(&declaration) {
        return Ok(value.clone());
    }
    if depth >= MAX_CONSTANT_DEPENDENCY_DEPTH || !active.insert(declaration) {
        let item = graph
            .module(declaration.module)
            .and_then(|module| module.syntax.items.get(declaration.item_index))
            .ok_or(Span { start: 0, end: 0 })?;
        return Err(item.span);
    }
    let module = graph
        .module(declaration.module)
        .ok_or(Span { start: 0, end: 0 })?;
    let item = module
        .syntax
        .items
        .get(declaration.item_index)
        .ok_or(Span { start: 0, end: 0 })?;
    let ItemKind::Variable(variable) = &item.kind else {
        active.remove(&declaration);
        return Err(item.span);
    };
    let Some(initializer) = &variable.initializer else {
        active.remove(&declaration);
        return Err(variable.name.span);
    };
    let value = evaluate_expression(
        initializer,
        &names[declaration.module.index()],
        graph,
        constants,
        names,
        values,
        active,
        depth + 1,
        None,
    );
    active.remove(&declaration);
    let value = value?;
    values.insert(declaration, value.clone());
    Ok(value)
}

#[allow(clippy::too_many_arguments)]
fn evaluate_expression(
    expression: &Expr,
    names: &ModuleNameResolution,
    graph: &ModuleGraph,
    constants: &HashSet<DeclarationId>,
    all_names: &[ModuleNameResolution],
    values: &mut HashMap<DeclarationId, ConstantValue>,
    active: &mut HashSet<DeclarationId>,
    depth: usize,
    local_constants: Option<&HashMap<LocalBindingId, ConstantValue>>,
) -> Result<ConstantValue, Span> {
    if depth >= MAX_CONSTANT_DEPENDENCY_DEPTH {
        return Err(expression.span);
    }
    match &expression.kind {
        ExprKind::Bool(value) => Ok(ConstantValue::Bool(*value)),
        ExprKind::String(value) => Ok(ConstantValue::String(value.clone())),
        ExprKind::Array(elements) => elements.iter().map(|element| {
            evaluate_expression(element, names, graph, constants, all_names, values, active, depth + 1, local_constants)
        }).collect::<Result<Arc<[_]>, _>>().map(ConstantValue::Array),
        ExprKind::Number { kind, source } => {
            let source = source.replace('_', "");
            match kind {
                crate::syntax::NumberLiteralKind::Integer => parse_integer_source(&source)
                    .and_then(|value| i64::try_from(value).ok())
                    .map(ConstantValue::Int)
                    .ok_or(expression.span),
                crate::syntax::NumberLiteralKind::Float => source
                    .parse::<f64>()
                    .ok()
                    .filter(|value| value.is_finite())
                    .map(|value| ConstantValue::Float(value.to_bits()))
                    .ok_or(expression.span),
            }
        }
        ExprKind::Name(name) => {
            let resolved = names.references.get(&name.span).copied().ok_or(name.span)?;
            if let ResolvedValue::Local(binding) = resolved {
                return local_constants
                    .and_then(|values| values.get(&binding))
                    .cloned()
                    .ok_or(name.span);
            }
            evaluate_reference(
                resolved, name.span, graph, constants, all_names, values, active, depth,
            )
        }
        ExprKind::Member {
            name,
            optional: false,
            ..
        } => {
            let resolved = names
                .member_references
                .get(&name.span)
                .copied()
                .ok_or(name.span)?;
            evaluate_reference(
                resolved, name.span, graph, constants, all_names, values, active, depth,
            )
        }
        ExprKind::Group(inner) => evaluate_expression(
            inner,
            names,
            graph,
            constants,
            all_names,
            values,
            active,
            depth + 1,
            local_constants,
        ),
        ExprKind::Unary {
            operator, operand, ..
        } => {
            if operator == "-"
                && let ExprKind::Number {
                    kind: crate::syntax::NumberLiteralKind::Integer,
                    source,
                } = &operand.kind
                && parse_integer_source(source) == Some(1u64 << 63)
            {
                return Ok(ConstantValue::Int(i64::MIN));
            }
            let value = evaluate_expression(
                operand,
                names,
                graph,
                constants,
                all_names,
                values,
                active,
                depth + 1,
                local_constants,
            )?;
            match (operator.as_str(), value) {
                ("+", value @ (ConstantValue::Int(_) | ConstantValue::Float(_))) => Ok(value),
                ("-", ConstantValue::Int(value)) => value
                    .checked_neg()
                    .map(ConstantValue::Int)
                    .ok_or(expression.span),
                ("-", ConstantValue::Float(value)) => {
                    Ok(ConstantValue::Float((-f64::from_bits(value)).to_bits()))
                }
                ("!", ConstantValue::Bool(value)) => Ok(ConstantValue::Bool(!value)),
                ("~", ConstantValue::Int(value)) => Ok(ConstantValue::Int(!value)),
                _ => Err(expression.span),
            }
        }
        ExprKind::Binary {
            operator,
            left,
            right,
        } => {
            let left = evaluate_expression(
                left,
                names,
                graph,
                constants,
                all_names,
                values,
                active,
                depth + 1,
                local_constants,
            )?;
            if operator == "&&" && left == ConstantValue::Bool(false) {
                return Ok(ConstantValue::Bool(false));
            }
            if operator == "||" && left == ConstantValue::Bool(true) {
                return Ok(ConstantValue::Bool(true));
            }
            let right = evaluate_expression(
                right,
                names,
                graph,
                constants,
                all_names,
                values,
                active,
                depth + 1,
                local_constants,
            )?;
            evaluate_binary(operator, left, right).ok_or(expression.span)
        }
        _ => Err(expression.span),
    }
}

pub(crate) fn evaluate_local_constant(
    expression: &Expr,
    names: &ModuleNameResolution,
    graph: &ModuleGraph,
    module_constants: &HashMap<DeclarationId, ConstantValue>,
    local_constants: &HashMap<LocalBindingId, ConstantValue>,
) -> Result<ConstantValue, Span> {
    let constants = module_constants.keys().copied().collect::<HashSet<_>>();
    let mut values = module_constants.clone();
    evaluate_expression(
        expression,
        names,
        graph,
        &constants,
        &[],
        &mut values,
        &mut HashSet::new(),
        0,
        Some(local_constants),
    )
}

pub(crate) fn parse_integer_source(source: &str) -> Option<u64> {
    let source = source.replace('_', "");
    let (digits, radix) = if let Some(value) = source
        .strip_prefix("0x")
        .or_else(|| source.strip_prefix("0X"))
    {
        (value, 16)
    } else if let Some(value) = source
        .strip_prefix("0b")
        .or_else(|| source.strip_prefix("0B"))
    {
        (value, 2)
    } else if let Some(value) = source
        .strip_prefix("0o")
        .or_else(|| source.strip_prefix("0O"))
    {
        (value, 8)
    } else {
        (source.as_str(), 10)
    };
    u64::from_str_radix(digits, radix).ok()
}

#[allow(clippy::too_many_arguments)]
fn evaluate_reference(
    resolved: ResolvedValue,
    span: Span,
    graph: &ModuleGraph,
    constants: &HashSet<DeclarationId>,
    all_names: &[ModuleNameResolution],
    values: &mut HashMap<DeclarationId, ConstantValue>,
    active: &mut HashSet<DeclarationId>,
    depth: usize,
) -> Result<ConstantValue, Span> {
    let ResolvedValue::Module(ModuleBinding::Declaration(declaration)) = resolved else {
        return Err(span);
    };
    if !constants.contains(&declaration) {
        return Err(span);
    }
    if let Some(value) = values.get(&declaration) {
        return Ok(value.clone());
    }
    evaluate_declaration(
        declaration,
        graph,
        all_names,
        constants,
        values,
        active,
        depth + 1,
    )
}

fn evaluate_binary(
    operator: &str,
    left: ConstantValue,
    right: ConstantValue,
) -> Option<ConstantValue> {
    use ConstantValue::{Bool, Float, Int, String};
    match (left, right) {
        (Int(left), Int(right)) => match operator {
            "+" => left.checked_add(right).map(Int),
            "-" => left.checked_sub(right).map(Int),
            "*" => left.checked_mul(right).map(Int),
            "/" => left.checked_div(right).map(Int),
            "%" => left.checked_rem(right).map(Int),
            "**" => u32::try_from(right)
                .ok()
                .and_then(|power| left.checked_pow(power))
                .map(Int),
            "==" => Some(Bool(left == right)),
            "!=" => Some(Bool(left != right)),
            "<" => Some(Bool(left < right)),
            ">" => Some(Bool(left > right)),
            "<=" => Some(Bool(left <= right)),
            ">=" => Some(Bool(left >= right)),
            _ => None,
        },
        (Float(left), Float(right)) => {
            let left = f64::from_bits(left);
            let right = f64::from_bits(right);
            match operator {
                "+" => finite_float(left + right),
                "-" => finite_float(left - right),
                "*" => finite_float(left * right),
                "/" if right != 0.0 => finite_float(left / right),
                "%" if right != 0.0 => finite_float(left % right),
                "**" => finite_float(left.powf(right)),
                "==" => Some(Bool(left == right)),
                "!=" => Some(Bool(left != right)),
                "<" => Some(Bool(left < right)),
                ">" => Some(Bool(left > right)),
                "<=" => Some(Bool(left <= right)),
                ">=" => Some(Bool(left >= right)),
                _ => None,
            }
        }
        (Bool(left), Bool(right)) => match operator {
            "&&" => Some(Bool(left && right)),
            "||" => Some(Bool(left || right)),
            "==" => Some(Bool(left == right)),
            "!=" => Some(Bool(left != right)),
            _ => None,
        },
        (String(left), String(right)) => match operator {
            "+" => Some(String(left + &right)),
            "==" => Some(Bool(left == right)),
            "!=" => Some(Bool(left != right)),
            "<" => Some(Bool(left < right)),
            ">" => Some(Bool(left > right)),
            "<=" => Some(Bool(left <= right)),
            ">=" => Some(Bool(left >= right)),
            _ => None,
        },
        _ => None,
    }
}

fn finite_float(value: f64) -> Option<ConstantValue> {
    value
        .is_finite()
        .then(|| ConstantValue::Float(value.to_bits()))
}

fn record_constant_reference(
    resolved: ResolvedValue,
    span: Span,
    graph: &ModuleGraph,
    constants: &HashSet<DeclarationId>,
    dependencies: &mut Vec<ConstantDependency>,
) -> Result<(), Span> {
    let ResolvedValue::Module(ModuleBinding::Declaration(target)) = resolved else {
        return Err(span);
    };
    if !constants.contains(&target) {
        return Err(span);
    }
    if graph
        .module(target.module)
        .and_then(|module| module.syntax.items.get(target.item_index))
        .is_none()
    {
        return Err(span);
    }
    dependencies.push(ConstantDependency { target, span });
    Ok(())
}

fn visit_constant(
    declaration: DeclarationId,
    graph: &ModuleGraph,
    dependencies: &HashMap<DeclarationId, Vec<ConstantDependency>>,
    state: &mut HashMap<DeclarationId, u8>,
    reported: &mut HashSet<(DeclarationId, usize)>,
    diagnostics: &mut Vec<SemanticDiagnostic>,
    depth: usize,
) {
    if depth >= MAX_CONSTANT_DEPENDENCY_DEPTH {
        diagnostics.push(diagnostic(
            graph,
            Some(declaration.module),
            graph.modules()[declaration.module.index()].syntax.items[declaration.item_index]
                .span
                .start,
            SemanticDiagnosticCode::ResourceLimit,
            "constant dependency graph exceeds the supported depth",
        ));
        state.insert(declaration, 2);
        return;
    }
    state.insert(declaration, 1);
    if let Some(edges) = dependencies.get(&declaration) {
        for edge in edges {
            match state.get(&edge.target).copied().unwrap_or(0) {
                0 => visit_constant(
                    edge.target,
                    graph,
                    dependencies,
                    state,
                    reported,
                    diagnostics,
                    depth + 1,
                ),
                1 if reported.insert((declaration, edge.span.start)) => {
                    diagnostics.push(diagnostic(
                        graph,
                        Some(declaration.module),
                        edge.span.start,
                        SemanticDiagnosticCode::UnsupportedTypeRule,
                        "constant dependency cycle is not allowed",
                    ))
                }
                _ => {}
            }
        }
    }
    state.insert(declaration, 2);
}

fn sorted_declarations(values: &HashSet<DeclarationId>) -> Vec<DeclarationId> {
    let mut declarations = values.iter().copied().collect::<Vec<_>>();
    declarations.sort_by_key(|declaration| (declaration.module, declaration.item_index));
    declarations
}

fn diagnostic(
    graph: &ModuleGraph,
    module: impl Into<Option<ModuleId>>,
    byte_offset: usize,
    code: SemanticDiagnosticCode,
    message: &str,
) -> SemanticDiagnostic {
    let path = module
        .into()
        .and_then(|module| graph.module(module))
        .map_or_else(
            || {
                graph
                    .modules()
                    .first()
                    .map_or_else(PathBuf::new, |module| module.path.clone())
            },
            |module| module.path.clone(),
        );
    SemanticDiagnostic {
        path,
        byte_offset,
        code,
        message: message.to_owned(),
    }
}
