//! First body-checking pass for typed declarations and core expressions.
//!
//! This pass deliberately returns diagnostics for language forms whose rules
//! are not implemented yet. It never treats an unsupported expression as
//! `Any`; only its successful result may participate in checked-program
//! publication.

use crate::module_analysis::ModuleAnalysis;
use crate::module_graph::{ModuleGraph, ModuleId};
use crate::semantic::{
    DeclarationId, LocalBindingId, ModuleBinding, ResolvedValue, SemanticDiagnostic,
    SemanticDiagnosticCode,
};
use crate::syntax::{
    Block, Expr, ExprKind, ItemKind, LambdaBody, MatchPattern, NumberLiteralKind, Stmt, StmtKind,
    TemplatePart, VariableKind,
};
use crate::type_definitions::TypeDefinitionTable;
use crate::type_properties::is_equality_comparable;
use crate::types::{BuiltinType, TypeId, TypeKind, TypeStore};
use std::collections::{HashMap, HashSet};
use std::path::PathBuf;

#[derive(Clone, Debug, Default, Eq, PartialEq)]
pub struct BodyAnalysis {
    /// Body and module-initializer facts, ordered by canonical module order.
    pub modules: Vec<ModuleBodyAnalysis>,
    /// Fully evaluated module constants keyed by declaration identity.
    pub constants: HashMap<DeclarationId, crate::constant_analysis::ConstantValue>,
    /// Fully evaluated local constants keyed by lexical binding identity.
    pub local_constants: HashMap<LocalBindingId, crate::constant_analysis::ConstantValue>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct ModuleBodyAnalysis {
    pub module: ModuleId,
    /// Inferred types for expressions, keyed by source span.
    pub expression_types: HashMap<crate::syntax::Span, TypeId>,
    /// Nominal method calls resolved across the complete source graph.
    pub variadic_calls: HashMap<crate::syntax::Span, (usize, TypeId)>,
    pub method_references: HashMap<crate::syntax::Span, crate::semantic::MethodDeclarationId>,
    /// Source types for values that need the checked scalar-to-optional wrapper.
    pub narrowed_reads: HashMap<crate::syntax::Span, TypeId>,
    pub optional_injections: HashMap<crate::syntax::Span, TypeId>,
    /// Canonical types for lexical bindings in this module.
    pub local_types: HashMap<LocalBindingId, TypeId>,
    /// Whether a resolved lexical binding can be reassigned in its scope.
    pub local_mutability: HashMap<LocalBindingId, bool>,
}

fn collect_enum_payload_type_arguments(
    declared: TypeId,
    actual: TypeId,
    declaration: DeclarationId,
    inferred: &mut [Option<TypeId>],
    types: &TypeStore,
) -> Result<(), ()> {
    let declared_kind = types.get(declared).map_err(|_| ())?.clone();
    let actual_kind = types.get(actual).map_err(|_| ())?.clone();
    match (declared_kind, actual_kind) {
        (TypeKind::Variable(variable), _) if variable.owner() == declaration => {
            let Some(slot) = inferred.get_mut(variable.ordinal() as usize) else {
                return Err(());
            };
            match slot {
                Some(previous) if *previous != actual => Err(()),
                Some(_) => Ok(()),
                None => {
                    *slot = Some(actual);
                    Ok(())
                }
            }
        }
        (TypeKind::Array(declared), TypeKind::Array(actual)) => {
            collect_enum_payload_type_arguments(declared, actual, declaration, inferred, types)
        }
        (
            TypeKind::Nominal {
                arguments: declared,
                ..
            },
            TypeKind::Nominal {
                arguments: actual, ..
            },
        ) => {
            for (declared, actual) in declared.into_iter().zip(actual) {
                collect_enum_payload_type_arguments(
                    declared,
                    actual,
                    declaration,
                    inferred,
                    types,
                )?;
            }
            Ok(())
        }
        _ => Ok(()),
    }
}

/// Check named function bodies, explicitly typed module initializers, and
/// top-level executable statements in the statically reachable source graph.
///
/// The pass checks primitive expressions, typed locals, direct function values
/// and calls, assignments to local bindings, conditions, and returns. Every
/// other expression form is rejected with `UnsupportedTypeRule` until its
/// semantics have an explicit implementation. Callers must publish the
/// result only together with successful declaration analysis.
fn infer_function_type_arguments(
    declared: TypeId,
    actual: TypeId,
    declaration: DeclarationId,
    inferred: &mut [Option<TypeId>],
    types: &TypeStore,
) -> Result<(), ()> {
    let declared_kind = types.get(declared).map_err(|_| ())?;
    let actual_kind = types.get(actual).map_err(|_| ())?;
    match (declared_kind, actual_kind) {
        (TypeKind::Variable(variable), _) if variable.owner() == declaration => {
            let slot = inferred.get_mut(variable.ordinal() as usize).ok_or(())?;
            match slot {
                Some(previous) if *previous != actual => Err(()),
                Some(_) => Ok(()),
                None => {
                    *slot = Some(actual);
                    Ok(())
                }
            }
        }
        (TypeKind::Task(declared), TypeKind::Task(actual))
        | (TypeKind::Array(declared), TypeKind::Array(actual))
        | (TypeKind::Optional(declared), TypeKind::Optional(actual)) => {
            infer_function_type_arguments(*declared, *actual, declaration, inferred, types)
        }
        (
            TypeKind::Nominal {
                arguments: declared,
                ..
            },
            TypeKind::Nominal {
                arguments: actual, ..
            },
        )
        | (TypeKind::Union(declared), TypeKind::Union(actual)) => {
            for (declared, actual) in declared.iter().zip(actual) {
                infer_function_type_arguments(*declared, *actual, declaration, inferred, types)?;
            }
            Ok(())
        }
        _ => Ok(()),
    }
}

fn substitute_function_type(
    ty: TypeId,
    declaration: DeclarationId,
    arguments: &[TypeId],
    types: &mut TypeStore,
) -> Option<TypeId> {
    let kind = types.get(ty).ok()?.clone();
    if let TypeKind::Variable(variable) = kind
        && variable.owner() == declaration
    {
        return arguments.get(variable.ordinal() as usize).copied();
    }
    let kind = types.get(ty).ok()?.clone();
    let replacement = match kind {
        TypeKind::Array(inner) => TypeKind::Array(substitute_function_type(
            inner,
            declaration,
            arguments,
            types,
        )?),
        TypeKind::Pointer(inner) => TypeKind::Pointer(substitute_function_type(
            inner,
            declaration,
            arguments,
            types,
        )?),
        TypeKind::Optional(inner) => TypeKind::Optional(substitute_function_type(
            inner,
            declaration,
            arguments,
            types,
        )?),
        TypeKind::Task(inner) => TypeKind::Task(substitute_function_type(
            inner,
            declaration,
            arguments,
            types,
        )?),
        TypeKind::Nominal {
            declaration: owner,
            arguments: items,
        } => TypeKind::Nominal {
            declaration: owner,
            arguments: items
                .into_iter()
                .map(|item| substitute_function_type(item, declaration, arguments, types))
                .collect::<Option<_>>()?,
        },
        TypeKind::Union(items) => TypeKind::Union(
            items
                .into_iter()
                .map(|item| substitute_function_type(item, declaration, arguments, types))
                .collect::<Option<_>>()?,
        ),
        TypeKind::Function { parameters, result } => TypeKind::Function {
            parameters: parameters
                .into_iter()
                .map(|item| substitute_function_type(item, declaration, arguments, types))
                .collect::<Option<_>>()?,
            result: substitute_function_type(result, declaration, arguments, types)?,
        },
        leaf => leaf,
    };
    types.intern(replacement).ok()
}

pub fn analyze_bodies(
    graph: &ModuleGraph,
    analysis: &mut ModuleAnalysis<'_>,
) -> Result<BodyAnalysis, Vec<SemanticDiagnostic>> {
    let ModuleAnalysis {
        module_symbols,
        initialization,
        value_names,
        function_signatures,
        type_names,
        module_values,
        prelude_functions,
        host_functions,
        lowered_type_roots,
        types,
        ..
    } = analysis;
    let types = std::sync::Arc::get_mut(types).ok_or_else(|| {
        vec![diagnostic(
            graph,
            graph.modules().first().map(|module| module.id),
            0,
            SemanticDiagnosticCode::InvalidSemanticInput,
            "type graph was shared before checked-program publication",
        )]
    })?;
    let definitions = TypeDefinitionTable::new(graph, type_names).map_err(|error| {
        vec![diagnostic(
            graph,
            graph.modules().first().map(|module| module.id),
            0,
            error.diagnostic_code(),
            format!("invalid type-definition input during body analysis: {error:?}"),
        )]
    })?;
    let (constants, mut diagnostics) = match crate::constant_analysis::validate_constants(
        graph,
        value_names,
        module_values,
        types,
    ) {
        Ok(constants) => (constants, Vec::new()),
        Err(diagnostics) => (HashMap::new(), diagnostics),
    };
    let mut inferred_constants = constants.iter().collect::<Vec<_>>();
    inferred_constants.sort_by_key(|(declaration, _)| (declaration.module, declaration.item_index));
    for (declaration, constant) in inferred_constants {
        if let std::collections::hash_map::Entry::Vacant(entry) = module_values.entry(*declaration)
            && let Some(ty) = crate::constant_analysis::inferred_constant_type(constant, types)
        {
            entry.insert(ty);
        }
    }
    if value_names.len() != graph.modules().len()
        || module_symbols.len() != graph.modules().len()
        || lowered_type_roots.len() != graph.modules().len()
        || graph.modules().iter().any(|module| {
            value_names
                .get(module.id.index())
                .is_none_or(|names| names.module != module.id)
                || module_symbols
                    .get(module.id.index())
                    .is_none_or(|symbols| symbols.module != module.id)
        })
    {
        return Err(vec![diagnostic(
            graph,
            graph.modules().first().map(|module| module.id),
            0,
            SemanticDiagnosticCode::InvalidSemanticInput,
            "body-analysis inputs do not match the source graph",
        )]);
    }

    let mut expression_types = Vec::with_capacity(graph.modules().len());
    let mut local_constants = HashMap::new();
    for &module in &initialization.modules {
        let module = &graph.modules()[module.index()];
        let mut checker = FunctionBodyChecker {
            graph,
            module: module.id,
            names: &value_names[module.id.index()],
            signatures: function_signatures,
            definitions: &definitions,
            module_values,
            module_constants: &constants,
            prelude_functions,
            host_functions,
            type_roots: &lowered_type_roots[module.id.index()],
            lowered_type_roots,
            types: &mut *types,
            diagnostics: &mut diagnostics,
            locals: HashMap::new(),
            mutable_locals: HashMap::new(),
            initialized_locals: HashSet::new(),
            maybe_initialized_locals: HashSet::new(),
            expression_types: HashMap::new(),
            method_references: HashMap::new(),
            variadic_calls: HashMap::new(),
            protected_writes: Vec::new(),
            optional_injections: HashMap::new(),
            narrowed_reads: HashMap::new(),
            non_null_locals: HashSet::new(),
            local_constants: HashMap::new(),
            evaluated_local_constants: HashMap::new(),
            return_type: None,
            inferred_returns: None,
            loop_depth: 0,
            asynchronous_context: false,
            all_local_types: HashMap::new(),
            all_local_mutability: HashMap::new(),
            for_in_bindings: HashSet::new(),
        };



        for (item_index, item) in module.syntax.items.iter().enumerate() {
            match &item.kind {
                ItemKind::Variable(variable) => checker.module_variable(item_index, variable),
                ItemKind::TopLevel(statement) => {
                    checker.statement(statement);
                }
                _ => {}
            }
        }

        for (item_index, item) in module.syntax.items.iter().enumerate() {
            let methods = match &item.kind {
                ItemKind::Function(function) => vec![(function, function_signatures.get(DeclarationId { module: module.id, item_index }).map(|signature| (signature.parameters.as_slice(), signature.result, signature.asynchronous)), None)],
                ItemKind::Impl(implementation) => implementation.methods.iter().enumerate().map(|(method_index, function)| {
                    let method = crate::semantic::MethodDeclarationId { module: module.id, impl_item_index: item_index, method_index };
                    let signature = function_signatures.get_method(method);
                    let receiver = (!function.parameters.iter().any(|parameter| module.syntax.name_text(parameter.name) == "self"))
                        .then(|| checker.type_roots.get(&implementation.target_type.span).copied()).flatten();
                    (function, signature.map(|signature| (signature.parameters.as_slice(), signature.result, signature.asynchronous)), receiver)
                }).collect(),
                _ => continue,
            };
            for (function, signature, receiver_type) in methods {
            let Some((parameters, result, asynchronous)) = signature else {
                checker.report(
                    function.name.span.start,
                    SemanticDiagnosticCode::InvalidSemanticInput,
                    "function signature is missing after successful signature analysis",
                );
                continue;
            };
            checker.locals.clear();
            checker.non_null_locals.clear();
            checker.mutable_locals.clear();
            checker.local_constants.clear();
            checker.initialized_locals.clear();
            checker.maybe_initialized_locals.clear();
            checker.return_type = Some(result);
            checker.asynchronous_context = asynchronous;

            for (parameter, parameter_signature) in
                function.parameters.iter().zip(parameters)
            {
                let Some(binding) = checker.names.locals.get(&parameter.name.span).copied() else {
                    checker.report(
                        parameter.name.span.start,
                        SemanticDiagnosticCode::InvalidSemanticInput,
                        "resolved parameter binding is missing",
                    );
                    continue;
                };
                let ty = if parameter_signature.variadic {
                    let Ok(array) = checker.types.intern(TypeKind::Array(parameter_signature.ty)) else {
                        checker.report(parameter.name.span.start, SemanticDiagnosticCode::ResourceLimit,
                            "could not construct variadic parameter array type");
                        continue;
                    };
                    array
                } else {
                    parameter_signature.ty
                };
                checker.locals.insert(binding, ty);
                checker.all_local_types.insert(binding, ty);
                checker
                    .all_local_mutability
                    .insert(binding, parameter.mutable);
                checker.mutable_locals.insert(binding, parameter.mutable);
                checker.initialized_locals.insert(binding);
                checker.maybe_initialized_locals.insert(binding);
                if let Some(default) = &parameter.default {
                    if parameter_signature.variadic {
                        checker.mismatch(parameter.name.span.start, "a variadic parameter cannot have a default");
                    } else {
                        checker.expression(default, Some(parameter_signature.ty));
                        let _ = checker.builtin(BuiltinType::Bool, parameter.name.span.start);
                    }
                }
            }

            if let Some(receiver_type) = receiver_type {
                if let Some(binding) = checker.names.locals.get(&function.name.span).copied() {
                    checker.locals.insert(binding, receiver_type);
                    checker.all_local_types.insert(binding, receiver_type);
                    checker.all_local_mutability.insert(binding, false);
                    checker.mutable_locals.insert(binding, false);
                    checker.initialized_locals.insert(binding);
                    checker.maybe_initialized_locals.insert(binding);
                }
            }

            let flow = checker.block(&function.body);
            if flow.falls_through && !checker.is_void(result) {
                checker.report(
                    function.body.span.end,
                    SemanticDiagnosticCode::MissingReturn,
                    "function may reach its end without returning a value",
                );
            }
            }
        }
        let evaluated_constants = std::mem::take(&mut checker.evaluated_local_constants);
        let checked_expression_types = std::mem::take(&mut checker.expression_types);
        let checked_variadic_calls = std::mem::take(&mut checker.variadic_calls);
        let checked_method_references = std::mem::take(&mut checker.method_references);
        let checked_narrowed_reads = std::mem::take(&mut checker.narrowed_reads);
        let checked_optional_injections = std::mem::take(&mut checker.optional_injections);
        let checked_local_types = std::mem::take(&mut checker.all_local_types);
        let checked_local_mutability = std::mem::take(&mut checker.all_local_mutability);
        drop(checker);
        for (item_index, item) in module.syntax.items.iter().enumerate() {
            let ItemKind::Impl(implementation) = &item.kind else { continue; };
            let Some(interface_syntax) = &implementation.interface_type else { continue; };
            let interface_id = lowered_type_roots[module.id.index()].get(&interface_syntax.span).and_then(|ty| match types.get(*ty).ok()? {
                TypeKind::Interface(declaration) => Some(*declaration), _ => None,
            });
            let Some(interface_id) = interface_id else { continue; };
            let interface = graph.module(interface_id.module).and_then(|module| module.syntax.items.get(interface_id.item_index));
            let Some(ItemKind::Interface(interface)) = interface.map(|item| &item.kind) else { continue; };
            for required in &interface.methods {
                let method_name = graph.module(interface_id.module).unwrap().syntax.name_text(required.name);
                let Some((_, method)) = implementation.methods.iter().enumerate().find(|(_, method)| module.syntax.name_text(method.name) == method_name) else {
                    diagnostics.push(diagnostic(graph, Some(module.id), required.name.span.start, SemanticDiagnosticCode::InvalidFunctionSignature, format!("implementation is missing interface method '{method_name}'")));
                    continue;
                };
                let Some(method_index) = implementation.methods.iter().position(|candidate| std::ptr::eq(candidate, method)) else { continue; };
                let id = crate::semantic::MethodDeclarationId { module: module.id, impl_item_index: item_index, method_index };
                let Some(signature) = function_signatures.get_method(id) else { continue; };
                let Some((expected_parameters, expected_result)) = function_signatures.interface_method(interface_id, method_name) else { continue; };
                let receiver_offset = usize::from(method.parameters.first().is_some_and(|parameter| module.syntax.name_text(parameter.name) == "self"));
                let actual_parameters = &signature.parameters[receiver_offset..];
                if actual_parameters.len() != expected_parameters.len()
                    || actual_parameters.iter().zip(expected_parameters).any(|(actual, expected)| actual.ty != expected.ty)
                    || signature.result != *expected_result {
                    diagnostics.push(diagnostic(graph, Some(module.id), method.name.span.start, SemanticDiagnosticCode::InvalidFunctionSignature, format!("implementation method '{method_name}' does not match its interface signature")));
                }
            }
        }
        local_constants.extend(evaluated_constants);
        expression_types.push(ModuleBodyAnalysis {
            module: module.id,
            expression_types: checked_expression_types,
            method_references: checked_method_references,
            variadic_calls: checked_variadic_calls,
            optional_injections: checked_optional_injections,
            narrowed_reads: checked_narrowed_reads,
            local_types: checked_local_types,
            local_mutability: checked_local_mutability,
        });
    }

    if diagnostics.is_empty() {
        expression_types.sort_by_key(|module| module.module);
        Ok(BodyAnalysis {
            modules: expression_types,
            constants,
            local_constants,
        })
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

struct FunctionBodyChecker<'a> {
    graph: &'a ModuleGraph,
    module: ModuleId,
    names: &'a crate::semantic::ModuleNameResolution,
    signatures: &'a crate::signatures::FunctionSignatures,
    definitions: &'a TypeDefinitionTable<'a>,
    module_values: &'a mut HashMap<DeclarationId, TypeId>,
    module_constants: &'a HashMap<DeclarationId, crate::constant_analysis::ConstantValue>,
    prelude_functions: &'a HashMap<crate::semantic::PreludeBindingId, TypeId>,
    host_functions: &'a HashMap<crate::module_graph::HostFunctionId, TypeId>,
    type_roots: &'a HashMap<crate::syntax::Span, TypeId>,
    lowered_type_roots: &'a [HashMap<crate::syntax::Span, TypeId>],
    types: &'a mut TypeStore,
    diagnostics: &'a mut Vec<SemanticDiagnostic>,
    locals: HashMap<LocalBindingId, TypeId>,
    mutable_locals: HashMap<LocalBindingId, bool>,
    initialized_locals: HashSet<LocalBindingId>,
    maybe_initialized_locals: HashSet<LocalBindingId>,
    expression_types: HashMap<crate::syntax::Span, TypeId>,
    method_references: HashMap<crate::syntax::Span, crate::semantic::MethodDeclarationId>,
    protected_writes: Vec<HashSet<LocalBindingId>>,
    variadic_calls: HashMap<crate::syntax::Span, (usize, TypeId)>,
    narrowed_reads: HashMap<crate::syntax::Span, TypeId>,
    non_null_locals: HashSet<LocalBindingId>,
    optional_injections: HashMap<crate::syntax::Span, TypeId>,
    local_constants: HashMap<LocalBindingId, crate::constant_analysis::ConstantValue>,
    evaluated_local_constants: HashMap<LocalBindingId, crate::constant_analysis::ConstantValue>,
    return_type: Option<TypeId>,
    inferred_returns: Option<Vec<(crate::syntax::Span, Option<TypeId>)>>,
    loop_depth: usize,
    asynchronous_context: bool,
    all_local_types: HashMap<LocalBindingId, TypeId>,
    all_local_mutability: HashMap<LocalBindingId, bool>,
    for_in_bindings: HashSet<LocalBindingId>,
}

impl FunctionBodyChecker<'_> {
    fn module_variable(&mut self, item_index: usize, variable: &crate::syntax::Variable) {
        let declaration = DeclarationId {
            module: self.module,
            item_index,
        };
        let Some(initializer) = &variable.initializer else {
            self.unsupported(variable.name.span.start, "module values without initializers");
            return;
        };
        let expected = self.module_values.get(&declaration).copied();
        if expected.is_none() && variable.kind == VariableKind::Constant {
            self.report(variable.name.span.start, SemanticDiagnosticCode::MissingModuleValueType,
                "module constant requires a type annotation when its type cannot be inferred");
            return;
        }
        if let Some(ty) = self.expression(initializer, expected) {
            if expected.is_none() {
                if self.is_void(ty) {
                    self.mismatch(variable.name.span.start, "a module value cannot have void type");
                } else {
                    self.module_values.insert(declaration, ty);
                }
            }
        } else if expected.is_none() {
            self.report(variable.name.span.start, SemanticDiagnosticCode::MissingModuleValueType,
                "module value requires a type annotation when its type cannot be inferred");
        }
    }

    fn block(&mut self, block: &Block) -> ControlFlow {
        let mut flow = ControlFlow::fallthrough();
        for statement in &block.statements {
            let initialized_before = self.initialized_locals.clone();
            let maybe_before = self.maybe_initialized_locals.clone();
            let inferred_before = self.inferred_returns.as_ref().map(Vec::len);
            let non_null_before = self.non_null_locals.clone();
            let statement_flow = self.statement(statement);
            if flow.falls_through {
                flow = flow.then(statement_flow);
            } else {
                // Unreachable statements are still checked, but their writes
                // cannot affect any reachable successor state.
                self.initialized_locals = initialized_before;
                self.maybe_initialized_locals = maybe_before;
                self.non_null_locals = non_null_before;
                if let (Some(returns), Some(before)) = (&mut self.inferred_returns, inferred_before) {
                    returns.truncate(before);
                }
            }
        }
        flow
    }

    fn statement(&mut self, statement: &Stmt) -> ControlFlow {
        match &statement.kind {
            StmtKind::Block(block) => self.block(block),
            StmtKind::Variable(variable) => {
                let is_discard = self
                    .graph
                    .module(self.module)
                    .is_some_and(|module| module.syntax.name_text(variable.name) == "_");
                let binding = self.names.locals.get(&variable.name.span).copied();
                let declared_type = variable
                    .ty
                    .as_ref()
                    .and_then(|ty| self.type_roots.get(&ty.span).copied());
                let constant_value = if variable.kind == VariableKind::Constant {
                    match variable.initializer.as_ref() {
                        Some(initializer) => {
                            match crate::constant_analysis::evaluate_local_constant(
                                initializer,
                                self.names,
                                self.graph,
                                self.module_constants,
                                &self.local_constants,
                            ) {
                                Ok(value) => Some(value),
                                Err(span) => {
                                    self.report(
                                        span.start,
                                        SemanticDiagnosticCode::UnsupportedTypeRule,
                                        "local constant initializer is not safely evaluable",
                                    );
                                    None
                                }
                            }
                        }
                        None => {
                            self.report(
                                variable.name.span.start,
                                SemanticDiagnosticCode::UnsupportedTypeRule,
                                "a local constant requires an initializer",
                            );
                            None
                        }
                    }
                } else {
                    None
                };
                let inferred_type = variable
                    .initializer
                    .as_ref()
                    .and_then(|initializer| self.expression(initializer, declared_type));
                let ty = declared_type.or(inferred_type);
                let constant_value = if variable.kind == VariableKind::Constant {
                    if ty.is_some_and(|ty| {
                        !crate::constant_analysis::is_scalar_constant_type(ty, self.types)
                    }) {
                        self.report(
                            variable.name.span.start,
                            SemanticDiagnosticCode::UnsupportedTypeRule,
                            "local constants require a scalar bool, int, float, or string type",
                        );
                        None
                    } else {
                        constant_value
                    }
                } else {
                    None
                };
                if is_discard {
                    if ty.is_none() {
                        self.report(
                            variable.name.span.start,
                            SemanticDiagnosticCode::UnsupportedTypeRule,
                            "a discarded declaration still needs a typed or inferable value",
                        );
                    }
                    return ControlFlow::fallthrough();
                }
                match (binding, ty) {
                    (Some(binding), Some(ty)) => {
                        self.locals.insert(binding, ty);
                        self.all_local_types.insert(binding, ty);
                        self.all_local_mutability
                            .insert(binding, variable.kind == VariableKind::Mutable);
                        self.mutable_locals
                            .insert(binding, variable.kind == VariableKind::Mutable);
                        if let Some(value) = constant_value {
                            self.local_constants.insert(binding, value.clone());
                            self.evaluated_local_constants.insert(binding, value);
                        }
                        if variable.initializer.is_some() {
                            self.initialized_locals.insert(binding);
                            self.maybe_initialized_locals.insert(binding);
                        } else {
                            self.initialized_locals.remove(&binding);
                            self.maybe_initialized_locals.remove(&binding);
                        }
                    }
                    (None, _) => self.report(
                        variable.name.span.start,
                        SemanticDiagnosticCode::InvalidSemanticInput,
                        "resolved local declaration is missing",
                    ),
                    (_, None) => self.report(
                        variable.name.span.start,
                        SemanticDiagnosticCode::UnsupportedTypeRule,
                        "a local needs an annotation or an inferable initializer",
                    ),
                }
                ControlFlow::fallthrough()
            }
            StmtKind::Expression(expression) => {
                self.expression(expression, None);
                ControlFlow::fallthrough()
            }
            StmtKind::If {
                binding,
                condition,
                then_branch,
                else_branch,
            } => {
                let conditional_local = if let Some(name) = binding {
                    let value_type = self.expression(condition, None);
                    let payload = value_type.and_then(|ty| match self.types.get(ty) {
                        Ok(TypeKind::Optional(payload)) => Some(*payload),
                        Ok(TypeKind::Builtin(BuiltinType::Any | BuiltinType::Object)) => Some(ty),
                        _ => None,
                    });
                    if value_type.is_some() && payload.is_none() {
                        self.report(condition.span.start, SemanticDiagnosticCode::TypeMismatch,
                            "a conditional binding requires an optional, any, or object value");
                    }
                    let local = self.names.locals.get(&name.span).copied();
                    if let (Some(local), Some(payload)) = (local, payload) {
                        self.locals.insert(local, payload);
                        self.all_local_types.insert(local, payload);
                        self.mutable_locals.insert(local, false);
                        self.all_local_mutability.insert(local, false);
                        self.initialized_locals.insert(local);
                        self.maybe_initialized_locals.insert(local);
                    }
                    local
                } else {
                    let already_narrowed = self.non_null_guard(condition)
                        .filter(|(local, _)| self.non_null_locals.remove(local));
                    self.require_bool(condition);
                    if let Some((local, _)) = already_narrowed {
                        self.non_null_locals.insert(local);
                    }
                    None
                };
                let mut before = self.initialized_locals.clone();
                let mut maybe_before = self.maybe_initialized_locals.clone();
                if let Some(local) = conditional_local {
                    before.remove(&local);
                    maybe_before.remove(&local);
                }
                let non_null_before = self.non_null_locals.clone();
                let guard = if binding.is_none() { self.non_null_guard(condition) } else { None };
                if let Some((local, present)) = guard {
                    self.set_non_null(local, present);
                }
                let then_flow = self.block(then_branch);
                let non_null_then = self.non_null_locals.clone();
                if let Some(local) = conditional_local {
                    self.locals.remove(&local);
                    self.mutable_locals.remove(&local);
                    self.initialized_locals.remove(&local);
                    self.maybe_initialized_locals.remove(&local);
                }
                let then_state = self.initialized_locals.clone();
                let maybe_then_state = self.maybe_initialized_locals.clone();
                self.initialized_locals.clone_from(&before);
                self.maybe_initialized_locals.clone_from(&maybe_before);
                self.non_null_locals.clone_from(&non_null_before);
                if let Some((local, present)) = guard {
                    self.set_non_null(local, !present);
                }
                let else_flow = else_branch
                    .as_deref()
                    .map_or_else(ControlFlow::fallthrough, |branch| self.statement(branch));
                let else_falls = else_flow.falls_through;
                self.non_null_locals = match (then_flow.falls_through, else_falls) {
                    (true, true) => self.non_null_locals.intersection(&non_null_then).copied().collect(),
                    (true, false) => non_null_then,
                    (false, true) => std::mem::take(&mut self.non_null_locals),
                    (false, false) => non_null_before,
                };
                let else_state = self.initialized_locals.clone();
                let maybe_else_state = self.maybe_initialized_locals.clone();
                let reachable = [
                    then_flow
                        .falls_through
                        .then_some((&then_state, &maybe_then_state)),
                    else_falls.then_some((&else_state, &maybe_else_state)),
                ]
                .into_iter()
                .flatten()
                .collect::<Vec<_>>();
                if let Some((first_definite, first_possible)) = reachable.first().copied() {
                    self.initialized_locals = reachable
                        .iter()
                        .skip(1)
                        .fold(first_definite.clone(), |state, (definite, _)| {
                            state.intersection(definite).copied().collect()
                        });
                    self.maybe_initialized_locals = reachable
                        .iter()
                        .skip(1)
                        .fold(first_possible.clone(), |state, (_, possible)| {
                            state.union(possible).copied().collect()
                        });
                } else {
                    self.initialized_locals = before;
                    self.maybe_initialized_locals = maybe_before;
                }
                then_flow.union(else_flow)
            }
            StmtKind::While { condition, body } => {
                self.loop_depth += 1;
                self.require_bool(condition);
                let after_condition = self.initialized_locals.clone();
                let maybe_after_condition = self.maybe_initialized_locals.clone();
                let non_null_before = self.non_null_locals.clone();
                let body_flow = self.block(body);
                self.non_null_locals = non_null_before;
                self.loop_depth -= 1;
                self.initialized_locals = after_condition;
                self.maybe_initialized_locals
                    .extend(maybe_after_condition.iter().copied());
                let condition_always_true = matches!(condition.kind, ExprKind::Bool(true));
                ControlFlow {
                    falls_through: !condition_always_true || body_flow.breaks,
                    returns: body_flow.returns,
                    breaks: false,
                    continues: false,
                }
            }
            StmtKind::For {
                initializer,
                condition,
                update,
                body,
            } => {
                if let Some(initializer) = initializer {
                    let _ = self.statement(initializer);
                }
                self.loop_depth += 1;
                if let Some(condition) = condition {
                    self.require_bool(condition);
                }
                let after_condition = self.initialized_locals.clone();
                let maybe_after_condition = self.maybe_initialized_locals.clone();
                if let Some(update) = update {
                    self.expression(update, None);
                }
                let non_null_before = self.non_null_locals.clone();
                let body_flow = self.block(body);
                self.non_null_locals = non_null_before;
                self.loop_depth -= 1;
                self.initialized_locals = after_condition;
                self.maybe_initialized_locals
                    .extend(maybe_after_condition.iter().copied());
                let condition_always_true = condition
                    .as_ref()
                    .is_none_or(|condition| matches!(condition.kind, ExprKind::Bool(true)));
                ControlFlow {
                    falls_through: !condition_always_true || body_flow.breaks,
                    returns: body_flow.returns,
                    breaks: false,
                    continues: false,
                }
            }
            StmtKind::ForEach {
                binding,
                iterable,
                body,
            } => {
                let element_type = if let Some((start, end, _)) = iterable.range_bounds() {
                    let Some(int) = self.builtin(BuiltinType::Int, iterable.span.start) else {
                        return ControlFlow::fallthrough();
                    };
                    if self.builtin(BuiltinType::Bool, iterable.span.start).is_none() {
                        return ControlFlow::fallthrough();
                    }
                    for bound in [start, end] {
                        if self.expression(bound, None).is_some_and(|ty| ty != int) {
                            self.mismatch(bound.span.start, "integer range bounds must have int type");
                        }
                    }
                    int
                } else {
                    let Some(iterable_type) = self.expression(iterable, None) else {
                        return ControlFlow::fallthrough();
                    };
                    match self.types.get(iterable_type).ok().cloned() {
                        Some(TypeKind::Array(element)) => element,
                        _ => {
                            self.unsupported(iterable.span.start, "for-in over a value that is not an array or integer range");
                            return ControlFlow::fallthrough();
                        }
                    }
                };
                let Some(binding) = self.names.locals.get(&binding.span).copied() else {
                    self.report(
                        binding.span.start,
                        SemanticDiagnosticCode::InvalidSemanticInput,
                        "resolved for-in binding is missing",
                    );
                    return ControlFlow::fallthrough();
                };
                if self.initialized_locals.contains(&binding) {
                    self.report(
                        statement.span.start,
                        SemanticDiagnosticCode::InvalidSemanticInput,
                        "for-in binding identity is already active",
                    );
                }
                let initialized_before = self.initialized_locals.clone();
                let maybe_before = self.maybe_initialized_locals.clone();
                self.locals.insert(binding, element_type);
                self.all_local_types.insert(binding, element_type);
                self.all_local_mutability.insert(binding, false);
                self.mutable_locals.insert(binding, false);
                self.for_in_bindings.insert(binding);
                self.initialized_locals.insert(binding);
                self.maybe_initialized_locals.insert(binding);
                self.loop_depth += 1;
                let non_null_before = self.non_null_locals.clone();
                let body_flow = self.block(body);
                self.non_null_locals = non_null_before;
                self.loop_depth -= 1;
                self.for_in_bindings.remove(&binding);
                self.initialized_locals = initialized_before;
                self.maybe_initialized_locals = maybe_before;
                ControlFlow {
                    // The iterable may be empty, so the loop always has an exit
                    // edge even when every body path returns.
                    falls_through: true,
                    returns: body_flow.returns,
                    breaks: false,
                    continues: false,
                }
            }
            StmtKind::Match { value, arms } => {
                let non_null_before = self.non_null_locals.clone();
                let flow = self.check_match(statement.span, value, arms, |checker, body| {
                    checker.non_null_locals.clone_from(&non_null_before);
                    checker.block(body)
                });
                self.non_null_locals = non_null_before;
                flow
            }
            StmtKind::Return(value) => {
                if self.inferred_returns.is_some() {
                    let (span, ty) = match value {
                        Some(value) => {
                            let ty = self.expression(value, None);
                            if ty.is_some_and(|ty| self.is_void(ty)) {
                                self.report(statement.span.start, SemanticDiagnosticCode::InvalidReturn,
                                    "a void function cannot return a value");
                            }
                            (value.span, ty)
                        }
                        None => (statement.span, self.builtin(BuiltinType::Void, statement.span.start)),
                    };
                    self.inferred_returns.as_mut().unwrap().push((span, ty));
                    return ControlFlow::terminating();
                }
                let expected = self.return_type;
                match (value, expected) {
                    (None, Some(expected)) if !self.is_void(expected) => self.report(
                        statement.span.start,
                        SemanticDiagnosticCode::InvalidReturn,
                        "a non-void function must return a value",
                    ),
                    (Some(_), Some(expected)) if self.is_void(expected) => self.report(
                        statement.span.start,
                        SemanticDiagnosticCode::InvalidReturn,
                        "a void function cannot return a value",
                    ),
                    (Some(value), Some(expected)) => {
                        self.expression(value, Some(expected));
                    }
                    (None, Some(_)) => {}
                    (_, None) => self.report(
                        statement.span.start,
                        SemanticDiagnosticCode::InvalidSemanticInput,
                        "return statement is outside a function body",
                    ),
                }
                ControlFlow::terminating()
            }
            StmtKind::Break => {
                if self.loop_depth == 0 {
                    self.report(
                        statement.span.start,
                        SemanticDiagnosticCode::InvalidControlFlow,
                        "break must occur inside a loop",
                    );
                    ControlFlow::fallthrough()
                } else {
                    ControlFlow {
                        falls_through: false,
                        returns: false,
                        breaks: true,
                        continues: false,
                    }
                }
            }
            StmtKind::Continue => {
                if self.loop_depth == 0 {
                    self.report(
                        statement.span.start,
                        SemanticDiagnosticCode::InvalidControlFlow,
                        "continue must occur inside a loop",
                    );
                    ControlFlow::fallthrough()
                } else {
                    ControlFlow {
                        falls_through: false,
                        returns: false,
                        breaks: false,
                        continues: true,
                    }
                }
            }
            StmtKind::Throw(expression) => {
                if let Some(value_type) = self.expression(expression, None)
                    && self.is_void(value_type)
                {
                    self.report(
                        expression.span.start,
                        SemanticDiagnosticCode::TypeMismatch,
                        "throw requires a non-void value",
                    );
                }
                ControlFlow::terminating()
            }
            StmtKind::Try { body, catches } => {
                let before = self.initialized_locals.clone();
                let maybe_before = self.maybe_initialized_locals.clone();
                let non_null_before = self.non_null_locals.clone();
                self.protected_writes.push(HashSet::new());
                let mut flow = self.block(body);
                let mut maybe_after_try = self.maybe_initialized_locals.clone();
                maybe_after_try.extend(self.protected_writes.pop().unwrap());
                let mut exits = Vec::new();
                if flow.falls_through {
                    exits.push((self.initialized_locals.clone(), self.maybe_initialized_locals.clone()));
                }
                for clause in catches {
                    self.non_null_locals.clone_from(&non_null_before);
                    self.initialized_locals = before.clone();
                    self.maybe_initialized_locals = maybe_after_try.clone();
                    let binding = clause.name.and_then(|name| self.names.locals.get(&name.span).copied());
                    if let Some(binding) = binding {
                        let ty = match &clause.ty {
                            Some(ty) => self.type_roots.get(&ty.span).copied(),
                            None => self.builtin(BuiltinType::Any, clause.body.span.start),
                        };
                        if let Some(ty) = ty {
                            self.locals.insert(binding, ty);
                            self.all_local_types.insert(binding, ty);
                            self.mutable_locals.insert(binding, false);
                            self.all_local_mutability.insert(binding, false);
                            self.initialized_locals.insert(binding);
                            self.maybe_initialized_locals.insert(binding);
                        }
                    }
                    let caught = self.block(&clause.body);
                    flow = flow.union(caught);
                    if let Some(binding) = binding {
                        self.locals.remove(&binding);
                        self.mutable_locals.remove(&binding);
                        self.initialized_locals.remove(&binding);
                        self.maybe_initialized_locals.remove(&binding);
                    }
                    if caught.falls_through {
                        exits.push((self.initialized_locals.clone(), self.maybe_initialized_locals.clone()));
                    }
                }
                self.non_null_locals = non_null_before;
                if let Some((first, _)) = exits.first() {
                    self.initialized_locals = exits.iter().skip(1).fold(first.clone(), |current, (next, _)| {
                        current.intersection(next).copied().collect()
                    });
                    self.maybe_initialized_locals = exits.into_iter().flat_map(|(_, maybe)| maybe).collect();
                } else {
                    self.initialized_locals = before;
                    self.maybe_initialized_locals = maybe_before;
                }
                flow
            }
            StmtKind::Defer(block) => {
                let non_null_before = self.non_null_locals.clone();
                self.block(block);
                self.non_null_locals = non_null_before;
                ControlFlow::fallthrough()
            }
        }
    }

    fn check_match<T>(
        &mut self,
        span: crate::syntax::Span,
        value: &Expr,
        arms: &[crate::syntax::MatchArm<T>],
        mut visit: impl FnMut(&mut Self, &T) -> ControlFlow,
    ) -> ControlFlow {
        let Some(value_type) = self.expression(value, None) else {
            return ControlFlow::fallthrough();
        };
        let TypeKind::Nominal {
            declaration,
            arguments: _,
        } = self
            .types
            .get(value_type)
            .ok()
            .cloned()
            .unwrap_or(TypeKind::Builtin(BuiltinType::Any))
        else {
            self.report(
                value.span.start,
                SemanticDiagnosticCode::InvalidMatchScrutinee,
                "match scrutinee must have a nominal enum type",
            );
            for arm in arms {
                visit(self, &arm.body);
            }
            return ControlFlow::fallthrough();
        };
        let Some(enum_item) = self
            .graph
            .module(declaration.module)
            .and_then(|module| module.syntax.items.get(declaration.item_index))
        else {
            self.report(
                span.start,
                SemanticDiagnosticCode::InvalidSemanticInput,
                "match scrutinee type refers outside the module graph",
            );
            return ControlFlow::fallthrough();
        };
        let ItemKind::Enum(enum_definition) = &enum_item.kind else {
            self.report(
                value.span.start,
                SemanticDiagnosticCode::InvalidMatchScrutinee,
                "match scrutinee must have a nominal enum type",
            );
            for arm in arms {
                visit(self, &arm.body);
            }
            return ControlFlow::fallthrough();
        };

        let initialized_before = self.initialized_locals.clone();
        let maybe_initialized_before = self.maybe_initialized_locals.clone();
        let locals_before = self.locals.clone();
        let mutability_before = self.mutable_locals.clone();
        let constants_before = self.local_constants.clone();
        let mut seen_variants = HashSet::new();
        let mut saw_wildcard = false;
        let mut combined_flow = None;
        let mut reachable_states = Vec::new();
        for arm in arms {
            self.initialized_locals.clone_from(&initialized_before);
            self.maybe_initialized_locals
                .clone_from(&maybe_initialized_before);
            self.locals.clone_from(&locals_before);
            self.mutable_locals.clone_from(&mutability_before);
            self.local_constants.clone_from(&constants_before);

            let mut payload_types = Vec::new();
            match &arm.pattern {
                MatchPattern::Wildcard(_) => {
                    if saw_wildcard {
                        self.report(
                            arm.span.start,
                            SemanticDiagnosticCode::DuplicateMatchArm,
                            "wildcard match arm is unreachable after an earlier wildcard",
                        );
                    }
                    saw_wildcard = true;
                }
                MatchPattern::EnumVariant {
                    variant, payload, ..
                } => {
                    let Some((pattern_declaration, variant_index)) =
                        self.names.enum_match_variants.get(&variant.span).copied()
                    else {
                        self.report(
                            variant.span.start,
                            SemanticDiagnosticCode::InvalidMatchPattern,
                            "enum match variant was not resolved",
                        );
                        let flow = visit(self, &arm.body);
                        combined_flow = Some(
                            combined_flow
                                .map_or(flow, |previous: ControlFlow| previous.union(flow)),
                        );
                        continue;
                    };
                    if pattern_declaration != declaration {
                        self.report(
                            variant.span.start,
                            SemanticDiagnosticCode::InvalidMatchPattern,
                            "match variant belongs to a different enum declaration",
                        );
                    } else if !seen_variants.insert(variant_index) {
                        self.report(
                            variant.span.start,
                            SemanticDiagnosticCode::DuplicateMatchArm,
                            "enum variant appears more than once in a match",
                        );
                    }
                    if saw_wildcard {
                        self.report(
                            variant.span.start,
                            SemanticDiagnosticCode::DuplicateMatchArm,
                            "enum variant arm is unreachable after a wildcard arm",
                        );
                    }
                    match self.definitions.enum_variant_payloads(
                        value_type,
                        variant_index,
                        self.types,
                    ) {
                        Ok(types) => payload_types = types,
                        Err(error) => self.report(
                            variant.span.start,
                            error.diagnostic_code(),
                            format!("could not lower match payload types: {error:?}"),
                        ),
                    }
                    if payload.len() != payload_types.len() {
                        self.report(
                            variant.span.start,
                            SemanticDiagnosticCode::MatchPayloadArity,
                            format!(
                                "variant pattern expects {} payload binding(s), got {}",
                                payload_types.len(),
                                payload.len()
                            ),
                        );
                    }
                    for (binding_name, (payload_type, _)) in
                        payload.iter().zip(payload_types.iter())
                    {
                        let Some(binding_name) = binding_name else {
                            continue;
                        };
                        let Some(binding) = self.names.locals.get(&binding_name.span).copied()
                        else {
                            self.report(
                                binding_name.span.start,
                                SemanticDiagnosticCode::InvalidSemanticInput,
                                "enum payload binding has no resolved local identity",
                            );
                            continue;
                        };
                        self.locals.insert(binding, *payload_type);
                        self.mutable_locals.insert(binding, false);
                        self.all_local_types.insert(binding, *payload_type);
                        self.all_local_mutability.insert(binding, false);
                        self.initialized_locals.insert(binding);
                        self.maybe_initialized_locals.insert(binding);
                    }
                }
            }

            let flow = visit(self, &arm.body);
            combined_flow =
                Some(combined_flow.map_or(flow, |previous: ControlFlow| previous.union(flow)));
            if flow.falls_through {
                reachable_states.push((
                    self.initialized_locals.clone(),
                    self.maybe_initialized_locals.clone(),
                ));
            }
        }

        let exhaustive = saw_wildcard || seen_variants.len() == enum_definition.variants.len();
        if !exhaustive {
            self.report(
                span.start,
                SemanticDiagnosticCode::NonExhaustiveMatch,
                "match does not cover every enum variant; add the missing variants or `_`",
            );
        }

        self.locals = locals_before;
        self.mutable_locals = mutability_before;
        self.local_constants = constants_before;
        if exhaustive && !reachable_states.is_empty() {
            let (first_definite, first_possible) = &reachable_states[0];
            self.initialized_locals = reachable_states
                .iter()
                .skip(1)
                .fold(first_definite.clone(), |state, (definite, _)| {
                    state.intersection(definite).copied().collect()
                });
            self.maybe_initialized_locals = reachable_states
                .iter()
                .skip(1)
                .fold(first_possible.clone(), |state, (_, possible)| {
                    state.union(possible).copied().collect()
                });
        } else {
            self.initialized_locals = initialized_before;
            self.maybe_initialized_locals = maybe_initialized_before;
        }
        let flow = combined_flow.unwrap_or_else(ControlFlow::fallthrough);
        if exhaustive {
            flow
        } else {
            flow.union(ControlFlow::fallthrough())
        }
    }

    fn expression(&mut self, expression: &Expr, expected: Option<TypeId>) -> Option<TypeId> {
        let inferred = match &expression.kind {
            ExprKind::Name(name) => self.name_type(*name),
            ExprKind::Group(inner) => self.expression(inner, expected),
            ExprKind::Number { kind, source } => {
                let valid = match kind {
                    NumberLiteralKind::Integer => {
                        crate::constant_analysis::parse_integer_source(source)
                            .is_some_and(|value| value <= i64::MAX as u64)
                    }
                    NumberLiteralKind::Float => source
                        .replace('_', "")
                        .parse::<f64>()
                        .is_ok_and(f64::is_finite),
                };
                if !valid {
                    self.report(
                        expression.span.start,
                        SemanticDiagnosticCode::TypeMismatch,
                        "numeric literal is outside the runtime Int or finite Float range",
                    );
                    None
                } else {
                    Some(self.builtin(
                        match kind {
                            NumberLiteralKind::Integer => BuiltinType::Int,
                            NumberLiteralKind::Float => BuiltinType::Float,
                        },
                        expression.span.start,
                    )?)
                }
            }
            ExprKind::String(_) | ExprKind::Template(_) => {
                if let ExprKind::Template(parts) = &expression.kind {
                    for part in parts {
                        if let TemplatePart::Expression(value) = part {
                            self.expression(value, None);
                        }
                    }
                }
                Some(self.builtin(BuiltinType::String, expression.span.start)?)
            }
            ExprKind::Bool(_) => Some(self.builtin(BuiltinType::Bool, expression.span.start)?),
            ExprKind::Undefined => Some(self.builtin(BuiltinType::Any, expression.span.start)?),
            ExprKind::Null => match expected {
                Some(expected)
                    if matches!(
                        self.types.get(expected),
                        Ok(TypeKind::Optional(_)
                            | TypeKind::Builtin(BuiltinType::Any | BuiltinType::Object))
                    ) =>
                {
                    Some(expected)
                }
                _ => Some(self.builtin(BuiltinType::Null, expression.span.start)?),
            },
            ExprKind::Array(elements) => self.array_type(expression, elements, expected),
            ExprKind::Object(properties) => {
                for (_, value) in properties {
                    self.expression(value, None);
                }
                Some(self.builtin(BuiltinType::Object, expression.span.start)?)
            }
            ExprKind::Unary {
                operator,
                operand,
                prefix,
            } => self.unary_type(expression, operator, operand, *prefix),
            ExprKind::Binary {
                operator,
                left,
                right,
            } => self.binary_type(expression, operator, left, right),
            ExprKind::Assign {
                operator,
                target,
                value,
            } => self.assignment_type(expression, operator, target, value),
            ExprKind::Call { callee, arguments } => {
                self.call_type(expression, callee, arguments, expected)
            }
            ExprKind::Match { value, arms } => {
                let mut arm_types = Vec::with_capacity(arms.len());
                self.check_match(expression.span, value, arms, |checker, arm| {
                    arm_types.push(checker.expression(arm, expected));
                    ControlFlow::fallthrough()
                });
                let mut arm_types = arms.iter().zip(arm_types);
                let (_, first) = arm_types.next()?;
                let mut result = first?;
                for (arm, actual) in arm_types {
                    result = self.unify(arm.span.start, Some(result), actual)?;
                }
                for arm in arms {
                    if let Some(actual) = self.expression_types.get(&arm.body.span).copied() {
                        self.record_contextual_conversion(arm.body.span, actual, result);
                    }
                }
                Some(result)
            }
            ExprKind::Conditional {
                condition,
                then_value,
                else_value,
            } => {
                self.require_bool(condition);
                let then_type = self.expression(then_value, expected);
                let else_type = self.expression(else_value, expected.or(then_type));
                self.unify(expression.span.start, then_type, else_type)
            }
            ExprKind::Index { receiver, index } => {
                let receiver_type = self.expression(receiver, None);
                let int_type = self.builtin(BuiltinType::Int, index.span.start)?;
                self.expression(index, Some(int_type));
                match receiver_type.and_then(|ty| self.types.get(ty).ok().cloned()) {
                    Some(TypeKind::Array(element)) => Some(element),
                    _ => {
                        self.unsupported(expression.span.start, "indexing this receiver type");
                        None
                    }
                }
            }
            ExprKind::Member {
                receiver,
                name,
                optional,
                scoped: _,
            } => {
                if *optional {
                    self.unsupported(expression.span.start, "optional member access");
                    None
                } else if let Some(resolved) = self.names.member_references.get(&name.span).copied()
                {
                    self.module_member_type(resolved, name.span.start)
                } else {
                    let receiver_type = self.expression(receiver, None)?;
                    let field_name = self.graph.module(self.module)?.syntax.name_text(*name);
                    if field_name == "length"
                        && matches!(self.types.get(receiver_type), Ok(TypeKind::Array(_)))
                    {
                        Some(self.builtin(BuiltinType::Int, name.span.start)?)
                    } else {
                        match self
                            .definitions
                            .nominal_struct_fields(receiver_type, self.types)
                        {
                            Ok(fields) => fields
                                .into_iter()
                                .find(|(field, _, _, _)| field == field_name)
                                .map(|(_, ty, _, _)| ty)
                                .or_else(|| {
                                    self.report(
                                        name.span.start,
                                        SemanticDiagnosticCode::UnresolvedValueName,
                                        format!("struct has no field '{field_name}'"),
                                    );
                                    None
                                }),
                            Err(
                                crate::type_definitions::TypeDefinitionError::InvalidDeclaration,
                            ) => {
                                self.unsupported(
                                    expression.span.start,
                                    "member access on this value type",
                                );
                                None
                            }
                            Err(error) => {
                                self.report(
                                    expression.span.start,
                                    error.diagnostic_code(),
                                    format!("could not resolve struct field type: {error:?}"),
                                );
                                None
                            }
                        }
                    }
                }
            }
            ExprKind::Await(value) => self.await_type(expression, value),
            ExprKind::Lambda {
                asynchronous,
                parameters,
                body,
            } => self.lambda_type(expression, *asynchronous, parameters, body, expected),
            ExprKind::StructInit { name, fields } => {
                self.struct_init_type(expression, *name, fields, expected)
            }
            ExprKind::Cast { value, ty } => {
                let source = self.expression(value, None)?;
                let Some(target) = self.type_roots.get(&ty.span).copied() else {
                    self.report(
                        ty.span.start,
                        SemanticDiagnosticCode::InvalidSemanticInput,
                        "cast target has no resolved type identity",
                    );
                    return None;
                };
                let source_type = self.types.get(source).ok()?;
                let target_type = self.types.get(target).ok()?;
                let dynamic_cast = matches!(source_type, TypeKind::Builtin(BuiltinType::Any | BuiltinType::Object))
                    && !matches!(target_type, TypeKind::Builtin(BuiltinType::Void) | TypeKind::Interface(_));
                let array_cast = matches!((source_type, target_type), (TypeKind::Array(_), TypeKind::Array(_)));
                if dynamic_cast || array_cast || source == target {
                    Some(target)
                } else {
                    self.unsupported(expression.span.start, "this cast type pair");
                    None
                }
            }
            ExprKind::Function(_) => {
                self.unsupported(expression.span.start, "function expressions");
                None
            }
        };

        if let Some(actual) = inferred {
            if let Some(expected) = expected {
                self.require_assignable(expression.span.start, actual, expected);
                if self.record_contextual_conversion(expression.span, actual, expected) {
                    return Some(expected);
                }
            }
            self.expression_types.insert(expression.span, actual);
            Some(actual)
        } else {
            None
        }
    }

    fn record_contextual_conversion(
        &mut self,
        span: crate::syntax::Span,
        actual: TypeId,
        expected: TypeId,
    ) -> bool {
        if !self.is_optional_injection(actual, expected) {
            return false;
        }
        self.optional_injections.insert(span, actual);
        self.expression_types.insert(span, expected);
        true
    }

    fn struct_init_type(
        &mut self,
        expression: &Expr,
        name: crate::syntax::Name,
        initializers: &[(crate::syntax::Name, Expr)],
        expected: Option<TypeId>,
    ) -> Option<TypeId> {
        let Some(declaration) = self.definitions.declaration_at(self.module, name.span) else {
            self.report(
                name.span.start,
                SemanticDiagnosticCode::InvalidSemanticInput,
                "struct initializer is missing its resolved type declaration",
            );
            return None;
        };
        let nominal = match expected.and_then(|expected| self.types.get(expected).ok().cloned()) {
            Some(TypeKind::Nominal {
                declaration: expected_declaration,
                arguments,
            }) if expected_declaration == declaration => {
                match self.types.intern(TypeKind::Nominal {
                    declaration,
                    arguments,
                }) {
                    Ok(nominal) => nominal,
                    Err(error) => {
                        self.report(
                            expression.span.start,
                            SemanticDiagnosticCode::ResourceLimit,
                            format!("could not construct struct type identity: {error:?}"),
                        );
                        return None;
                    }
                }
            }
            _ => match self.types.intern(TypeKind::Nominal {
                declaration,
                arguments: Vec::new(),
            }) {
                Ok(nominal) => nominal,
                Err(error) => {
                    self.report(
                        expression.span.start,
                        SemanticDiagnosticCode::ResourceLimit,
                        format!("could not construct struct type identity: {error:?}"),
                    );
                    return None;
                }
            },
        };
        let fields = match self.definitions.nominal_struct_fields(nominal, self.types) {
            Ok(fields) => fields,
            Err(error) => {
                self.report(
                    expression.span.start,
                    error.diagnostic_code(),
                    format!("could not resolve struct initializer fields: {error:?}"),
                );
                return None;
            }
        };
        let mut initialized = HashSet::new();
        for (field_name, value) in initializers {
            let spelling = self
                .graph
                .module(self.module)
                .map(|module| module.syntax.name_text(*field_name))
                .unwrap_or_default()
                .to_owned();
            let Some((_, field_type, _, _)) = fields
                .iter()
                .find(|(known_name, _, _, _)| *known_name == spelling)
            else {
                self.report(
                    field_name.span.start,
                    SemanticDiagnosticCode::UnresolvedValueName,
                    format!("struct has no field '{spelling}'"),
                );
                self.expression(value, None);
                continue;
            };
            if !initialized.insert(spelling.clone()) {
                self.report(
                    field_name.span.start,
                    SemanticDiagnosticCode::TypeMismatch,
                    format!("struct field '{spelling}' is initialized more than once"),
                );
            }
            self.expression(value, Some(*field_type));
        }
        for (field_name, field_type, span, has_default) in &fields {
            if initialized.contains(field_name) {
                continue;
            }
            if *has_default {
                let default = self
                    .graph
                    .module(declaration.module)
                    .and_then(|module| module.syntax.items.get(declaration.item_index))
                    .and_then(|item| match &item.kind {
                        ItemKind::Struct(definition) => definition.fields.iter().find(|field| {
                            self.graph.module(declaration.module).is_some_and(|module| {
                                module.syntax.name_text(field.name) == field_name
                            })
                        }),
                        _ => None,
                    })
                    .and_then(|field| field.default.as_ref());
                if let Some(default) = default {
                    let actual = self.expression(default, Some(*field_type));
                    if let Some(actual) = actual {
                        self.require_assignable(default.span.start, actual, *field_type);
                    }
                }
            } else {
                self.report(
                    span.start,
                    SemanticDiagnosticCode::TypeMismatch,
                    format!("struct initializer is missing field '{field_name}'"),
                );
            }
        }
        Some(nominal)
    }

    fn lambda_type(
        &mut self,
        expression: &Expr,
        asynchronous: bool,
        parameters: &[crate::syntax::Parameter],
        body: &LambdaBody,
        expected: Option<TypeId>,
    ) -> Option<TypeId> {
        let contextual = expected.filter(|ty| !self.is_any(*ty));
        let (parameter_types, result) = if let Some(expected) = contextual {
            let TypeKind::Function { parameters: parameter_types, result } = self.types.get(expected).ok()?.clone()
            else {
                self.mismatch(expression.span.start, "a lambda requires an expected function type");
                return None;
            };
            if parameter_types.len() != parameters.len() {
                self.mismatch(expression.span.start, "lambda parameter count does not match its expected function type");
                return None;
            }
            let result = if asynchronous {
                let Ok(TypeKind::Task(result)) = self.types.get(result) else {
                    self.mismatch(expression.span.start, "an async lambda requires a function type returning Task<T>");
                    return None;
                };
                *result
            } else {
                result
            };
            (parameter_types, Some(result))
        } else {
            let mut parameter_types = Vec::with_capacity(parameters.len());
            for parameter in parameters {
                let Some(ty) = parameter.ty.as_ref().and_then(|ty| self.type_roots.get(&ty.span)).copied() else {
                    self.mismatch(parameter.name.span.start, "a lambda parameter requires a type without an expected function type");
                    return None;
                };
                parameter_types.push(ty);
            }
            (parameter_types, None)
        };

        // A closure body shares lexical bindings for name resolution and type
        // lookup, but its control-flow facts belong to a separate invocation.
        // Restore those facts after checking so closure writes cannot make an
        // outer local appear initialized during closure construction.
        let saved_locals = self.locals.clone();
        let saved_mutable = self.mutable_locals.clone();
        let saved_initialized = self.initialized_locals.clone();
        let saved_maybe_initialized = self.maybe_initialized_locals.clone();
        let saved_local_constants = self.local_constants.clone();
        let saved_evaluated_constants = self.evaluated_local_constants.clone();
        let saved_return_type = self.return_type;
        let saved_inferred_returns = std::mem::take(&mut self.inferred_returns);
        let saved_loop_depth = self.loop_depth;
        let saved_async_context = self.asynchronous_context;
        let saved_for_in_bindings = self.for_in_bindings.clone();
        let saved_non_null = self.non_null_locals.clone();
        let saved_protected_writes = std::mem::take(&mut self.protected_writes);

        self.return_type = result;
        self.inferred_returns = result.is_none().then(Vec::new);
        self.loop_depth = 0;
        self.asynchronous_context = asynchronous;
        let mut valid_parameters = true;
        for (parameter, ty) in parameters.iter().zip(parameter_types.iter().copied()) {
            if parameter.default.is_some() || parameter.variadic {
                self.unsupported(
                    parameter.name.span.start,
                    "default or variadic lambda parameters",
                );
                valid_parameters = false;
            }
            if let Some(annotation) = &parameter.ty {
                match self.type_roots.get(&annotation.span).copied() {
                    Some(annotated) if annotated == ty => {}
                    Some(_) => {
                        self.mismatch(
                            annotation.span.start,
                            "lambda parameter annotation does not match its expected function type",
                        );
                        valid_parameters = false;
                    }
                    None => {
                        self.report(
                            annotation.span.start,
                            SemanticDiagnosticCode::InvalidSemanticInput,
                            "lowered lambda parameter type is missing",
                        );
                        valid_parameters = false;
                    }
                }
            }
            let Some(binding) = self.names.locals.get(&parameter.name.span).copied() else {
                self.report(
                    parameter.name.span.start,
                    SemanticDiagnosticCode::InvalidSemanticInput,
                    "resolved lambda parameter binding is missing",
                );
                valid_parameters = false;
                continue;
            };
            self.locals.insert(binding, ty);
            self.mutable_locals.insert(binding, parameter.mutable);
            self.initialized_locals.insert(binding);
            self.maybe_initialized_locals.insert(binding);
            self.all_local_types.insert(binding, ty);
            self.all_local_mutability.insert(binding, parameter.mutable);
        }

        let checked_result = match body {
            LambdaBody::Expression(value) => self.expression(value, result),
            LambdaBody::Block(block) => {
                let flow = self.block(block);
                let inferred = match result {
                    Some(result) => Some(result),
                    None => self.infer_lambda_block_result(block.span, flow.falls_through),
                };
                if let Some(result) = inferred
                    && flow.falls_through && !self.is_void(result)
                {
                    self.report(block.span.end, SemanticDiagnosticCode::MissingReturn,
                        "lambda may reach its end without returning a value");
                }
                inferred
            }
        };

        self.locals = saved_locals;
        self.mutable_locals = saved_mutable;
        self.initialized_locals = saved_initialized;
        self.maybe_initialized_locals = saved_maybe_initialized;
        self.local_constants = saved_local_constants;
        self.evaluated_local_constants = saved_evaluated_constants;
        self.return_type = saved_return_type;
        self.inferred_returns = saved_inferred_returns;
        self.loop_depth = saved_loop_depth;
        self.asynchronous_context = saved_async_context;
        self.for_in_bindings = saved_for_in_bindings;
        self.non_null_locals = saved_non_null;
        self.protected_writes = saved_protected_writes;

        if !valid_parameters {
            return None;
        }
        let inferred = checked_result?;
        if let Some(contextual) = contextual {
            return Some(contextual);
        }
        let result = if asynchronous {
            self.types.intern(TypeKind::Task(inferred)).ok()?
        } else {
            inferred
        };
        self.types.intern(TypeKind::Function { parameters: parameter_types, result }).ok()
    }

    fn infer_lambda_block_result(&mut self, body: crate::syntax::Span, falls_through: bool) -> Option<TypeId> {
        let returns = self.inferred_returns.take()?;
        let mut values = returns.iter();
        let Some(&(_, first)) = values.next() else {
            return self.builtin(BuiltinType::Void, body.start);
        };
        let mut result = first?;
        for &(span, ty) in values {
            let ty = ty?;
            if result != ty && (self.is_void(result) || self.is_void(ty)) {
                self.mismatch(span.start, "lambda returns both a value and void");
                return None;
            }
            result = self.unify(span.start, Some(result), Some(ty))?;
        }
        if !falls_through {
            for (span, ty) in returns {
                self.record_contextual_conversion(span, ty?, result);
            }
        }
        Some(result)
    }

    fn local_read_binding(&self, expression: &Expr) -> Option<LocalBindingId> {
        match &expression.kind {
            ExprKind::Group(inner) => self.local_read_binding(inner),
            ExprKind::Name(name) => match self.names.references.get(&name.span) {
                Some(ResolvedValue::Local(binding)) => Some(*binding),
                _ => None,
            },
            _ => None,
        }
    }

    fn non_null_guard(&self, condition: &Expr) -> Option<(LocalBindingId, bool)> {
        let ExprKind::Binary { operator, left, right } = &condition.kind else {
            return match &condition.kind {
                ExprKind::Group(inner) => self.non_null_guard(inner),
                _ => None,
            };
        };
        let present = match operator.as_str() {
            "!=" => true,
            "==" => false,
            _ => return None,
        };
        let name = match (&left.kind, &right.kind) {
            (ExprKind::Name(name), ExprKind::Null) | (ExprKind::Null, ExprKind::Name(name)) => name,
            _ => return None,
        };
        let ResolvedValue::Local(local) = *self.names.references.get(&name.span)? else {
            return None;
        };
        let ty = *self.locals.get(&local)?;
        (self.mutable_locals.get(&local) == Some(&false)
            && matches!(self.types.get(ty), Ok(TypeKind::Optional(_))))
            .then_some((local, present))
    }

    fn set_non_null(&mut self, local: LocalBindingId, present: bool) {
        if present {
            self.non_null_locals.insert(local);
        } else {
            self.non_null_locals.remove(&local);
        }
    }

    fn name_type(&mut self, name: crate::syntax::Name) -> Option<TypeId> {
        let Some(resolved) = self.names.references.get(&name.span).copied() else {
            self.report(
                name.span.start,
                SemanticDiagnosticCode::InvalidSemanticInput,
                "resolved value reference is missing",
            );
            return None;
        };
        let ty = self.resolved_type(resolved, name.span.start)?;
        if let ResolvedValue::Local(local) = resolved
            && self.non_null_locals.contains(&local)
            && let Ok(TypeKind::Optional(inner)) = self.types.get(ty)
        {
            self.narrowed_reads.insert(name.span, ty);
            return Some(*inner);
        }
        Some(ty)
    }

    fn module_member_type(
        &mut self,
        resolved: ResolvedValue,
        byte_offset: usize,
    ) -> Option<TypeId> {
        self.resolved_type(resolved, byte_offset)
    }

    fn resolved_type(&mut self, resolved: ResolvedValue, byte_offset: usize) -> Option<TypeId> {
        match resolved {
            ResolvedValue::Local(binding) => {
                let ty = self.locals.get(&binding).copied();
                if ty.is_some() && !self.initialized_locals.contains(&binding) {
                    self.report(
                        byte_offset,
                        SemanticDiagnosticCode::UninitializedBinding,
                        "local value may be read before it is initialized",
                    );
                }
                ty.or_else(|| {
                    self.report(
                        byte_offset,
                        SemanticDiagnosticCode::UnsupportedTypeRule,
                        "local value type is unavailable at this point",
                    );
                    None
                })
            }
            ResolvedValue::Module(ModuleBinding::Declaration(declaration)) => {
                let Some(signature) = self.signatures.get(declaration) else {
                    return self.module_values.get(&declaration).copied().or_else(|| {
                        self.unsupported(byte_offset, "module-level non-function values");
                        None
                    });
                };
                let Some(item) = self
                    .graph
                    .module(declaration.module)
                    .and_then(|module| module.syntax.items.get(declaration.item_index))
                else {
                    self.report(
                        byte_offset,
                        SemanticDiagnosticCode::InvalidSemanticInput,
                        "function declaration identity is outside the source graph",
                    );
                    return None;
                };
                let ItemKind::Function(function) = &item.kind else {
                    self.unsupported(byte_offset, "module-level non-function values");
                    return None;
                };
                if !function.type_parameters.is_empty()
                    || signature
                        .parameters
                        .iter()
                        .any(|parameter| parameter.has_default || parameter.variadic)
                {
                    self.unsupported(
                        byte_offset,
                        "generic, default-argument, or variadic function values",
                    );
                    return None;
                }
                let parameters = signature
                    .parameters
                    .iter()
                    .map(|parameter| parameter.ty)
                    .collect();
                let result = if signature.asynchronous {
                    match self.types.intern(TypeKind::Task(signature.result)) {
                        Ok(task) => task,
                        Err(error) => {
                            self.report(
                                byte_offset,
                                SemanticDiagnosticCode::ResourceLimit,
                                format!("could not construct async task type: {error:?}"),
                            );
                            return None;
                        }
                    }
                } else {
                    signature.result
                };
                self.types
                    .intern(TypeKind::Function { parameters, result })
                    .map(Some)
                    .unwrap_or_else(|error| {
                        self.report(
                            byte_offset,
                            SemanticDiagnosticCode::ResourceLimit,
                            format!("could not intern function value type: {error:?}"),
                        );
                        None
                    })
            }
            ResolvedValue::Module(ModuleBinding::EnumVariant {
                declaration,
                variant_index,
            }) => self.enum_variant_type(declaration, variant_index, byte_offset),
            ResolvedValue::Module(ModuleBinding::HostFunction(binding)) => {
                self.host_functions.get(&binding).copied().or_else(|| {
                    self.report(
                        byte_offset,
                        SemanticDiagnosticCode::InvalidSemanticInput,
                        "resolved host function has no lowered signature",
                    );
                    None
                })
            }
            ResolvedValue::Prelude(binding) => {
                self.prelude_functions.get(&binding).copied().or_else(|| {
                    self.unsupported(byte_offset, "prelude values without a type contract");
                    None
                })
            }
            ResolvedValue::Module(ModuleBinding::Namespace(_)) => {
                self.unsupported(byte_offset, "prelude or module-namespace values");
                None
            }
        }
    }

    fn enum_variant_type(
        &mut self,
        declaration: DeclarationId,
        variant_index: usize,
        byte_offset: usize,
    ) -> Option<TypeId> {
        let Some(item) = self
            .graph
            .module(declaration.module)
            .and_then(|module| module.syntax.items.get(declaration.item_index))
        else {
            self.report(
                byte_offset,
                SemanticDiagnosticCode::InvalidSemanticInput,
                "enum variant declaration is outside the source graph",
            );
            return None;
        };
        let ItemKind::Enum(definition) = &item.kind else {
            self.report(
                byte_offset,
                SemanticDiagnosticCode::InvalidSemanticInput,
                "enum variant identity does not refer to an enum declaration",
            );
            return None;
        };
        if !definition.type_parameters.is_empty() {
            self.unsupported(byte_offset, "generic enum variant construction");
            return None;
        }
        let Some(variant) = definition.variants.get(variant_index) else {
            self.report(
                byte_offset,
                SemanticDiagnosticCode::InvalidSemanticInput,
                "enum variant index is outside its declaration",
            );
            return None;
        };
        let result = match self.types.intern(TypeKind::Nominal {
            declaration,
            arguments: Vec::new(),
        }) {
            Ok(result) => result,
            Err(error) => {
                self.report(
                    byte_offset,
                    SemanticDiagnosticCode::ResourceLimit,
                    format!("could not construct enum type identity: {error:?}"),
                );
                return None;
            }
        };
        if variant.payload.is_empty() {
            return Some(result);
        }
        let mut parameters = Vec::with_capacity(variant.payload.len());
        for payload in &variant.payload {
            match self
                .definitions
                .lower(declaration.module, payload, self.types)
            {
                Ok(parameter) => parameters.push(parameter),
                Err(error) => {
                    self.report(
                        byte_offset,
                        error.diagnostic_code(),
                        format!("could not lower enum variant payload: {error:?}"),
                    );
                    return None;
                }
            }
        }
        self.types
            .intern(TypeKind::Function { parameters, result })
            .map(Some)
            .unwrap_or_else(|error| {
                self.report(
                    byte_offset,
                    SemanticDiagnosticCode::ResourceLimit,
                    format!("could not construct enum variant constructor type: {error:?}"),
                );
                None
            })
    }

    fn array_type(
        &mut self,
        expression: &Expr,
        elements: &[Expr],
        expected: Option<TypeId>,
    ) -> Option<TypeId> {
        let expected_element = expected.and_then(|expected| match self.types.get(expected) {
            Ok(TypeKind::Array(element)) => Some(*element),
            _ => None,
        });
        let element_type = if let Some(element) = expected_element {
            for value in elements {
                self.expression(value, Some(element));
            }
            Some(element)
        } else {
            let Some(first) = elements.first() else {
                self.unsupported(
                    expression.span.start,
                    "an empty array without an array annotation",
                );
                return None;
            };
            let element = self.expression(first, None)?;
            for value in &elements[1..] {
                self.expression(value, Some(element));
            }
            Some(element)
        }?;
        self.types
            .intern(TypeKind::Array(element_type))
            .map(Some)
            .unwrap_or_else(|error| {
                self.report(
                    expression.span.start,
                    SemanticDiagnosticCode::ResourceLimit,
                    format!("could not intern array expression type: {error:?}"),
                );
                None
            })
    }

    fn unary_type(
        &mut self,
        expression: &Expr,
        operator: &str,
        operand: &Expr,
        _prefix: bool,
    ) -> Option<TypeId> {
        if matches!(operator, "++" | "--") {
            let Some(binding) = self.local_place_root(operand) else {
                self.unsupported(
                    operand.span.start,
                    "increment or decrement requires a place rooted in a local binding",
                );
                return None;
            };
            if self.for_in_bindings.contains(&binding)
                || !self.mutable_locals.get(&binding).copied().unwrap_or(false)
            {
                self.report(
                    operand.span.start,
                    SemanticDiagnosticCode::TypeMismatch,
                    "increment or decrement requires a mutable local, array, or struct binding",
                );
                return None;
            }
            let operand_type = self.expression(operand, None)?;
            if !matches!(
                self.types.get(operand_type),
                Ok(TypeKind::Builtin(BuiltinType::Int | BuiltinType::Float))
            ) {
                self.mismatch(
                    expression.span.start,
                    "increment or decrement requires an integer or float value",
                );
                return None;
            }
            return Some(operand_type);
        }
        if operator == "-"
            && let ExprKind::Number {
                kind: NumberLiteralKind::Integer,
                source,
            } = &operand.kind
            && crate::constant_analysis::parse_integer_source(source) == Some(1_u64 << 63)
        {
            let int_type = self.builtin(BuiltinType::Int, operand.span.start)?;
            self.expression_types.insert(operand.span, int_type);
            return Some(int_type);
        }
        let operand_type = self.expression(operand, None)?;
        let kind = self.types.get(operand_type).ok()?.clone();
        match (operator, kind) {
            ("!", TypeKind::Builtin(BuiltinType::Bool)) => Some(operand_type),
            ("+" | "-", TypeKind::Builtin(BuiltinType::Int | BuiltinType::Float)) => {
                Some(operand_type)
            }
            ("~", TypeKind::Builtin(BuiltinType::Int)) => Some(operand_type),
            _ => {
                self.mismatch(
                    expression.span.start,
                    "operator is not defined for this operand type",
                );
                None
            }
        }
    }

    fn is_null_literal(expression: &Expr) -> bool {
        match &expression.kind {
            ExprKind::Null => true,
            ExprKind::Group(inner) => Self::is_null_literal(inner),
            _ => false,
        }
    }

    fn binary_type(
        &mut self,
        expression: &Expr,
        operator: &str,
        left: &Expr,
        right: &Expr,
    ) -> Option<TypeId> {
        if matches!(operator, "==" | "!=") && Self::is_null_literal(left) {
            let right_type = self.expression(right, None)?;
            if matches!(self.types.get(right_type), Ok(TypeKind::Optional(_) | TypeKind::Builtin(BuiltinType::Null | BuiltinType::Any))) {
                self.expression(left, Some(right_type))?;
                return self.builtin(BuiltinType::Bool, expression.span.start);
            }
            self.mismatch(
                expression.span.start,
                "null equality requires a null or optional value",
            );
            return None;
        }
        let coalesced = if operator == "??" {
            self.local_read_binding(left).filter(|local| self.non_null_locals.remove(local))
        } else {
            None
        };
        let left_type = self.expression(left, None);
        if let Some(local) = coalesced {
            self.non_null_locals.insert(local);
        }
        let left_type = left_type?;
        let left_kind = self.types.get(left_type).ok()?.clone();
        let right_expected = if operator == "??" {
            match left_kind {
                TypeKind::Optional(inner) => inner,
                _ => {
                    self.mismatch(left.span.start, "left operand of ?? must be optional");
                    return None;
                }
            }
        } else {
            left_type
        };
        let right_type = self.expression(right, Some(right_expected))?;
        if self.is_any(left_type) || self.is_any(right_type) {
            if matches!(operator, "==" | "!=") && Self::is_null_literal(right) {
                return self.builtin(BuiltinType::Bool, expression.span.start);
            }
            self.unsupported(expression.span.start, "operators on dynamic any values");
            return None;
        }
        if matches!(operator, "===" | "!==") {
            if !matches!(self.types.get(left_type), Ok(TypeKind::Pointer(_))) {
                self.unsupported(expression.span.start, "identity comparison for this type");
                return None;
            }
            return self.builtin(BuiltinType::Bool, expression.span.start);
        }
        if matches!(operator, "==" | "!=") {
            if Self::is_null_literal(right)
                && matches!(self.types.get(left_type), Ok(TypeKind::Optional(_)))
            {
                return self.builtin(BuiltinType::Bool, expression.span.start);
            }
            if matches!(self.types.get(left_type), Ok(TypeKind::Function { .. })) {
                if left_type == right_type {
                    return self.builtin(BuiltinType::Bool, expression.span.start);
                }
                self.mismatch(expression.span.start, "function equality requires matching signatures");
                return None;
            }
            match is_equality_comparable(left_type, self.definitions, self.types) {
                Ok(true) => {}
                Ok(false) => {
                    self.mismatch(
                        expression.span.start,
                        "equality is not defined for this type",
                    );
                    return None;
                }
                Err(error) => {
                    self.report(
                        expression.span.start,
                        error.diagnostic_code(),
                        format!("could not determine equality support: {error:?}"),
                    );
                    return None;
                }
            }
            return self.builtin(BuiltinType::Bool, expression.span.start);
        }
        let left_kind = self.types.get(left_type).ok()?.clone();
        let result = match (operator, left_kind) {
            ("&&" | "||", TypeKind::Builtin(BuiltinType::Bool)) => left_type,
            ("+", TypeKind::Builtin(BuiltinType::String)) => left_type,
            (
                "+" | "-" | "*" | "/" | "%" | "**",
                TypeKind::Builtin(BuiltinType::Int | BuiltinType::Float),
            ) => left_type,
            (
                "<" | ">" | "<=" | ">=",
                TypeKind::Builtin(BuiltinType::Int | BuiltinType::Float | BuiltinType::String),
            ) => {
                return self.builtin(BuiltinType::Bool, expression.span.start);
            }
            ("??", TypeKind::Optional(inner)) => inner,
            _ => {
                self.mismatch(
                    expression.span.start,
                    "operator is not defined for these operand types",
                );
                return None;
            }
        };
        if operator == "??" {
            // CFG lowering branches on an explicit Bool null check. Keep the
            // Bool identity in the checked type arena even when the source
            // module contains no other Bool expression.
            self.builtin(BuiltinType::Bool, expression.span.start)?;
        }
        Some(result)
    }

    fn assignment_type(
        &mut self,
        expression: &Expr,
        operator: &str,
        target: &Expr,
        value: &Expr,
    ) -> Option<TypeId> {
        let compound_operator = match operator {
            "=" => None,
            "+=" => Some("+"),
            "-=" => Some("-"),
            "*=" => Some("*"),
            "/=" => Some("/"),
            "%=" => Some("%"),
            _ => {
                self.unsupported(expression.span.start, "this assignment operator");
                return None;
            }
        };
        let has_global_root = matches!(
            self.place_root(target),
            Some(ResolvedValue::Module(ModuleBinding::Declaration(_)))
        );
        if Self::place_projection_count(target) > 1 || has_global_root {
            return self.nested_projected_assignment_type(
                expression,
                compound_operator,
                target,
                value,
            );
        }
        if let ExprKind::Index { receiver, index } = &target.kind {
            return self.array_element_assignment_type(
                expression,
                compound_operator,
                receiver,
                index,
                target,
                value,
            );
        }
        if let ExprKind::Member {
            receiver,
            name,
            optional: false,
            scoped: false,
        } = &target.kind
        {
            return self.struct_field_assignment_type(
                expression,
                compound_operator,
                receiver,
                name,
                target,
                value,
            );
        }
        let ExprKind::Name(name) = &target.kind else {
            self.unsupported(expression.span.start, "assignment to members or indexes");
            return None;
        };
        let Some(resolved) = self.names.references.get(&name.span).copied() else {
            self.report(
                target.span.start,
                SemanticDiagnosticCode::InvalidSemanticInput,
                "assignment target has no resolved value identity",
            );
            return None;
        };
        if let ResolvedValue::Module(ModuleBinding::Declaration(declaration)) = resolved {
            let Some(ty) = self.module_values.get(&declaration).copied() else {
                self.unsupported(
                    target.span.start,
                    "assignment to non-variable module values",
                );
                return None;
            };
            let is_mutable = self
                .graph
                .module(declaration.module)
                .and_then(|module| module.syntax.items.get(declaration.item_index))
                .is_some_and(|item| {
                    matches!(
                        &item.kind,
                        crate::syntax::ItemKind::Variable(variable)
                            if variable.kind == crate::syntax::VariableKind::Mutable
                    )
                });
            if !is_mutable {
                self.report(
                    target.span.start,
                    SemanticDiagnosticCode::TypeMismatch,
                    "assignment requires a mutable module variable",
                );
                return None;
            }
            if let Some(binary_operator) = compound_operator {
                let result = self.binary_type(expression, binary_operator, target, value)?;
                self.require_assignable(expression.span.start, result, ty);
            } else {
                self.expression(value, Some(ty))?;
            }
            return Some(ty);
        }
        let ResolvedValue::Local(binding) = resolved else {
            self.unsupported(target.span.start, "assignment to non-local values");
            return None;
        };
        if self.for_in_bindings.contains(&binding) {
            self.report(
                target.span.start,
                SemanticDiagnosticCode::TypeMismatch,
                "cannot assign to an immutable for-in binding",
            );
            return None;
        }
        let is_mutable = self.mutable_locals.get(&binding).copied().unwrap_or(false);
        if !is_mutable && self.loop_depth > 0 {
            self.unsupported(
                target.span.start,
                "delayed immutable assignment inside a loop",
            );
            return None;
        }
        if !is_mutable && self.maybe_initialized_locals.contains(&binding) {
            self.report(
                target.span.start,
                SemanticDiagnosticCode::TypeMismatch,
                "cannot assign to an already initialized immutable local",
            );
            return None;
        }
        let expected = self.locals.get(&binding).copied()?;
        if let Some(binary_operator) = compound_operator {
            let result = self.binary_type(expression, binary_operator, target, value)?;
            self.require_assignable(expression.span.start, result, expected);
        } else {
            self.expression(value, Some(expected))?;
        }
        self.initialized_locals.insert(binding);
        for writes in &mut self.protected_writes {
            writes.insert(binding);
        }
        self.maybe_initialized_locals.insert(binding);
        Some(expected)
    }

    fn nested_projected_assignment_type(
        &mut self,
        expression: &Expr,
        compound_operator: Option<&str>,
        target: &Expr,
        value: &Expr,
    ) -> Option<TypeId> {
        let Some(root) = self.place_root(target) else {
            self.unsupported(
                target.span.start,
                "projected assignment requires a mutable storage root",
            );
            return None;
        };
        let local_binding = match root {
            ResolvedValue::Local(binding) => {
                if self.for_in_bindings.contains(&binding)
                    || !self.mutable_locals.get(&binding).copied().unwrap_or(false)
                {
                    self.report(
                        target.span.start,
                        SemanticDiagnosticCode::TypeMismatch,
                        "projected assignment requires a mutable local root",
                    );
                    return None;
                }
                Some(binding)
            }
            ResolvedValue::Module(ModuleBinding::Declaration(declaration)) => {
                if !self.module_values.contains_key(&declaration) {
                    self.unsupported(
                        target.span.start,
                        "projected assignment to non-variable module values",
                    );
                    return None;
                }
                let mutable = self
                    .graph
                    .module(declaration.module)
                    .and_then(|module| module.syntax.items.get(declaration.item_index))
                    .is_some_and(|item| {
                        matches!(
                            &item.kind,
                            crate::syntax::ItemKind::Variable(variable)
                                if variable.kind == crate::syntax::VariableKind::Mutable
                        )
                    });
                if !mutable {
                    self.report(
                        target.span.start,
                        SemanticDiagnosticCode::TypeMismatch,
                        "projected assignment requires a mutable module variable",
                    );
                    return None;
                }
                None
            }
            _ => {
                self.unsupported(
                    target.span.start,
                    "projected assignment to non-storage values",
                );
                return None;
            }
        };
        let target_type = self.expression(target, None)?;
        if let Some(operator) = compound_operator {
            let result = self.binary_type(expression, operator, target, value)?;
            self.require_assignable(expression.span.start, result, target_type);
        } else {
            self.expression(value, Some(target_type))?;
        }
        if let Some(binding) = local_binding {
            self.initialized_locals.insert(binding);
            self.maybe_initialized_locals.insert(binding);
        }
        Some(target_type)
    }

    fn place_root(&self, place: &Expr) -> Option<ResolvedValue> {
        match &place.kind {
            ExprKind::Name(name) => {
                self.names
                    .references
                    .get(&name.span)
                    .copied()
                    .filter(|resolved| {
                        matches!(
                            resolved,
                            ResolvedValue::Local(_)
                                | ResolvedValue::Module(ModuleBinding::Declaration(_))
                        )
                    })
            }
            ExprKind::Index { receiver, .. }
            | ExprKind::Member {
                receiver,
                optional: false,
                scoped: false,
                ..
            } => self.place_root(receiver),
            _ => None,
        }
    }

    fn local_place_root(&self, place: &Expr) -> Option<LocalBindingId> {
        match self.place_root(place)? {
            ResolvedValue::Local(binding) => Some(binding),
            _ => None,
        }
    }

    fn place_projection_count(place: &Expr) -> usize {
        match &place.kind {
            ExprKind::Index { receiver, .. }
            | ExprKind::Member {
                receiver,
                optional: false,
                scoped: false,
                ..
            } => Self::place_projection_count(receiver).saturating_add(1),
            _ => 0,
        }
    }

    fn struct_field_assignment_type(
        &mut self,
        expression: &Expr,
        compound_operator: Option<&str>,
        receiver: &Expr,
        name: &crate::syntax::Name,
        target: &Expr,
        value: &Expr,
    ) -> Option<TypeId> {
        let ExprKind::Name(receiver_name) = receiver.kind else {
            self.unsupported(
                receiver.span.start,
                "struct field assignment through non-local values",
            );
            return None;
        };
        let Some(ResolvedValue::Local(binding)) =
            self.names.references.get(&receiver_name.span).copied()
        else {
            self.unsupported(
                receiver.span.start,
                "struct field assignment to non-local values",
            );
            return None;
        };
        if self.for_in_bindings.contains(&binding)
            || !self.mutable_locals.get(&binding).copied().unwrap_or(false)
        {
            self.report(
                receiver.span.start,
                SemanticDiagnosticCode::TypeMismatch,
                "struct field assignment requires a mutable local binding",
            );
            return None;
        }

        let receiver_type = self.expression(receiver, None)?;
        if !matches!(self.types.get(receiver_type), Ok(TypeKind::Nominal { .. })) {
            self.report(
                target.span.start,
                SemanticDiagnosticCode::TypeMismatch,
                "struct field assignment requires a nominal struct",
            );
            return None;
        }
        let field_name = self
            .graph
            .module(self.module)?
            .syntax
            .name_text(*name)
            .to_owned();
        let fields = match self
            .definitions
            .nominal_struct_fields(receiver_type, self.types)
        {
            Ok(fields) => fields,
            Err(error) => {
                self.report(
                    name.span.start,
                    error.diagnostic_code(),
                    format!("could not resolve struct assignment field: {error:?}"),
                );
                return None;
            }
        };
        let Some((_, field_type, _, _)) = fields
            .into_iter()
            .find(|(field, _, _, _)| *field == field_name)
        else {
            self.report(
                name.span.start,
                SemanticDiagnosticCode::UnresolvedValueName,
                format!("struct has no field '{field_name}'"),
            );
            return None;
        };
        if let Some(operator) = compound_operator {
            let result = self.binary_type(expression, operator, target, value)?;
            self.require_assignable(expression.span.start, result, field_type);
        } else {
            self.expression(value, Some(field_type))?;
        }
        Some(field_type)
    }

    fn array_element_assignment_type(
        &mut self,
        expression: &Expr,
        compound_operator: Option<&str>,
        receiver: &Expr,
        index: &Expr,
        target: &Expr,
        value: &Expr,
    ) -> Option<TypeId> {
        let ExprKind::Name(receiver_name) = receiver.kind else {
            self.unsupported(
                receiver.span.start,
                "array assignment through non-local values",
            );
            return None;
        };
        let Some(ResolvedValue::Local(binding)) =
            self.names.references.get(&receiver_name.span).copied()
        else {
            self.unsupported(receiver.span.start, "array assignment to non-local values");
            return None;
        };
        if self.for_in_bindings.contains(&binding)
            || !self.mutable_locals.get(&binding).copied().unwrap_or(false)
        {
            self.report(
                receiver.span.start,
                SemanticDiagnosticCode::TypeMismatch,
                "array element assignment requires a mutable local binding",
            );
            return None;
        }
        let receiver_type = self.expression(receiver, None)?;
        let element_type = match self.types.get(receiver_type).ok()?.clone() {
            TypeKind::Array(element) => element,
            _ => {
                self.report(
                    receiver.span.start,
                    SemanticDiagnosticCode::TypeMismatch,
                    "array element assignment requires an array",
                );
                return None;
            }
        };
        let int_type = self.builtin(BuiltinType::Int, index.span.start)?;
        if let Some(operator) = compound_operator {
            let result = self.binary_type(expression, operator, target, value)?;
            self.require_assignable(expression.span.start, result, element_type);
        } else {
            self.expression(index, Some(int_type))?;
            self.expression(value, Some(element_type))?;
        }
        Some(element_type)
    }

    fn call_type(
        &mut self,
        expression: &Expr,
        callee: &Expr,
        arguments: &[Expr],
        expected: Option<TypeId>,
    ) -> Option<TypeId> {
        if let ExprKind::Member { receiver, name, optional: false, scoped: false } = &callee.kind {
            let namespace_receiver = if let ExprKind::Name(receiver_name) = receiver.kind {
                matches!(self.names.references.get(&receiver_name.span), Some(ResolvedValue::Module(ModuleBinding::Namespace(_))))
            } else { false };
            let receiver_type = if namespace_receiver { None } else { self.expression(receiver, None) };
            if let Some(receiver_type) = receiver_type
                && let Ok(TypeKind::Interface(interface)) = self.types.get(receiver_type).cloned() {
                let method_name = self.graph.module(self.module)?.syntax.name_text(*name).to_owned();
                let Some((parameters, result)) = self.signatures.interface_method(interface, &method_name).cloned() else {
                    self.report(name.span.start, SemanticDiagnosticCode::UnresolvedValueName, format!("interface has no method '{method_name}'"));
                    return None;
                };
                if parameters.len() != arguments.len() {
                    self.mismatch(expression.span.start, "interface method argument count does not match its signature");
                    return None;
                }
                for (argument, parameter) in arguments.iter().zip(&parameters) {
                    self.expression(argument, Some(parameter.ty));
                }
                let function_type = self.types.intern(TypeKind::Function { parameters: parameters.iter().map(|parameter| parameter.ty).collect(), result }).ok()?;
                self.expression_types.insert(callee.span, function_type);
                return Some(result);
            }
            if let Some(receiver_type) = receiver_type
                && let Ok(TypeKind::Nominal { declaration: concrete, .. }) = self.types.get(receiver_type).cloned()
            {
                let method_name = self.graph.module(self.module)?.syntax.name_text(*name).to_owned();
                let mut candidates = Vec::new();
                let mut found_name = false;
                for module in self.graph.modules() {
                    let Some(type_roots) = self.lowered_type_roots.get(module.id.index()) else { continue };
                    for (impl_item_index, item) in module.syntax.items.iter().enumerate() {
                        let ItemKind::Impl(implementation) = &item.kind else { continue };
                        let Some(target) = type_roots.get(&implementation.target_type.span) else { continue };
                        if !matches!(self.types.get(*target), Ok(TypeKind::Nominal { declaration, .. }) if *declaration == concrete) {
                            continue;
                        }
                        for (method_index, function) in implementation.methods.iter().enumerate() {
                            if module.syntax.name_text(function.name) != method_name {
                                continue;
                            }
                            found_name = true;
                            let method = crate::semantic::MethodDeclarationId { module: module.id, impl_item_index, method_index };
                            let Some(signature) = self.signatures.get_method(method) else { continue };
                            let receiver_parameter = usize::from(function.parameters.first().is_some_and(|parameter| {
                                module.syntax.name_text(parameter.name) == "self"
                            }));
                            let parameters = &signature.parameters[receiver_parameter..];
                            if Self::accepts_argument_count(parameters, arguments.len()) {
                                candidates.push((method, parameters.to_vec(), signature.result, signature.asynchronous));
                            }
                        }
                    }
                }
                if found_name {
                    if candidates.is_empty() {
                        self.mismatch(expression.span.start, "method argument count does not match its signature");
                        return None;
                    }
                    let mut actual_types = Vec::new();
                    if candidates.len() > 1 {
                        for argument in arguments {
                            let contextual = matches!(&argument.kind, ExprKind::Null)
                                || matches!(&argument.kind, ExprKind::Array(elements) if elements.is_empty())
                                || matches!(&argument.kind, ExprKind::Lambda { .. });
                            actual_types.push(if contextual { None } else { Some(self.expression(argument, None)?) });
                        }

                        let mut best_score = None;
                        let mut best = None;
                        for (index, (_, parameters, _, _)) in candidates.iter().enumerate() {
                            let mut cost = if parameters.last().is_some_and(|parameter| parameter.variadic) {
                                100
                            } else {
                                parameters.len().saturating_sub(arguments.len())
                            };
                            let mut compatible = true;
                            for (position, (actual, argument)) in actual_types.iter().zip(arguments).enumerate() {
                                let parameter = parameters.get(position).unwrap_or_else(|| parameters.last().unwrap());
                                match actual {
                                    Some(actual) if *actual == parameter.ty => {}
                                    Some(actual) if self.assignable(*actual, parameter.ty) => {
                                        cost += if self.is_any(parameter.ty) { 2 } else { 1 };
                                    }
                                    None if self.contextual_argument_matches(argument, parameter.ty) => {
                                        cost += if self.is_any(parameter.ty) { 2 } else { 0 };
                                    }
                                    _ => {
                                        compatible = false;
                                        break;
                                    }
                                }
                            }
                            if compatible {
                                if best_score.is_none_or(|previous| cost < previous) {
                                    best_score = Some(cost);
                                    best = Some(index);
                                } else if best_score == Some(cost) {
                                    best = None;
                                }
                            }
                        }
                        let Some(best) = best else {
                            let message = if best_score.is_some() { "method call is ambiguous" } else { "no method overload matches the argument types" };
                            self.mismatch(expression.span.start, message);
                            return None;
                        };
                        let selected = candidates.swap_remove(best);
                        candidates.clear();
                        candidates.push(selected);
                    }
                    let (method, parameters, result, asynchronous) = candidates.pop()?;
                    for (index, argument) in arguments.iter().enumerate() {
                        let parameter = parameters.get(index).unwrap_or_else(|| parameters.last().unwrap());
                        if let Some(actual) = actual_types.get(index).copied().flatten() {
                            self.require_assignable(argument.span.start, actual, parameter.ty);
                            self.record_contextual_conversion(argument.span, actual, parameter.ty);
                        } else {
                            self.expression(argument, Some(parameter.ty))?;
                        }
                    }
                    let result = if asynchronous { self.types.intern(TypeKind::Task(result)).ok()? } else { result };
                    let function_type = self.call_signature(expression.span, &parameters, result)?;
                    self.expression_types.insert(callee.span, function_type);
                    self.method_references.insert(name.span, method);
                    return Some(result);
                }
            }
        }
        if let ExprKind::Member { name, .. } = &callee.kind
            && let Some(ResolvedValue::Module(ModuleBinding::EnumVariant {
                declaration,
                variant_index,
            })) = self.names.member_references.get(&name.span).copied()
        {
            let constructor = self.enum_variant_constructor_type(
                declaration,
                variant_index,
                expected,
                arguments,
                expression.span.start,
            )?;
            self.expression_types.insert(callee.span, constructor);
            return self.apply_call_type(expression, callee.span.start, constructor, arguments);
        }

        if let ExprKind::Member {
            receiver,
            name,
            optional: false,
            scoped: false,
        } = &callee.kind
            && self.graph.module(self.module)?.syntax.name_text(*name) == "append"
            && let ExprKind::Name(receiver_name) = &receiver.kind
            && let Some(ResolvedValue::Local(binding)) =
                self.names.references.get(&receiver_name.span).copied()
        {
            return self.array_append_type(expression, receiver, binding, arguments);
        }

        if let Some(declaration) = self.direct_function_declaration(callee)
            && let Some(ItemKind::Function(function)) = self.graph.module(declaration.module)
                .and_then(|module| module.syntax.items.get(declaration.item_index))
                .map(|item| &item.kind)
        {
            if !function.type_parameters.is_empty() {
                return self.generic_call_type(expression, callee, declaration, arguments);
            }
            if let Some(signature) = self.signatures.get(declaration).cloned()
                && signature.parameters.iter().any(|parameter| parameter.variadic || parameter.has_default)
            {
                if !Self::accepts_argument_count(&signature.parameters, arguments.len()) {
                    self.mismatch(expression.span.start, "function arguments do not match its signature");
                    return None;
                }
                for (index, argument) in arguments.iter().enumerate() {
                    let parameter = signature.parameters.get(index).or_else(|| signature.parameters.last())?;
                    self.expression(argument, Some(parameter.ty))?;
                }
                let result = if signature.asynchronous {
                    self.types.intern(TypeKind::Task(signature.result)).ok()?
                } else {
                    signature.result
                };
                let callee_type = self.call_signature(expression.span, &signature.parameters, result)?;
                let mut inner = callee;
                self.expression_types.insert(inner.span, callee_type);
                while let ExprKind::Group(value) = &inner.kind {
                    inner = value;
                    self.expression_types.insert(inner.span, callee_type);
                }
                return Some(result);
            }
        }

        let callee_type = self.expression(callee, None)?;
        self.apply_call_type(expression, callee.span.start, callee_type, arguments)
    }

    fn contextual_argument_matches(&self, argument: &Expr, expected: TypeId) -> bool {
        match (&argument.kind, self.types.get(expected)) {
            (ExprKind::Null, Ok(TypeKind::Optional(_) | TypeKind::Builtin(BuiltinType::Null | BuiltinType::Any)))
            | (ExprKind::Array(_), Ok(TypeKind::Array(_))) => true,
            (ExprKind::Lambda { parameters, asynchronous, .. },
                Ok(TypeKind::Function { parameters: expected, result })) => {
                parameters.len() == expected.len()
                    && (!asynchronous || matches!(self.types.get(*result), Ok(TypeKind::Task(_))))
                    && parameters.iter().zip(expected).all(|(parameter, ty)| {
                        parameter.ty.as_ref().is_none_or(|annotation| {
                            self.type_roots.get(&annotation.span) == Some(ty)
                        })
                    })
            }
            _ => false,
        }
    }

    fn accepts_argument_count(parameters: &[crate::signatures::ParameterSignature], count: usize) -> bool {
        if parameters.last().is_some_and(|parameter| parameter.variadic) {
            // The packed tail occupies the last positional slot.
            return count >= parameters.len() - 1;
        }
        count <= parameters.len() && parameters[count..].iter().all(|parameter| parameter.has_default)
    }

    fn call_signature(
        &mut self,
        span: crate::syntax::Span,
        parameters: &[crate::signatures::ParameterSignature],
        result: TypeId,
    ) -> Option<TypeId> {
        let mut types = parameters.iter().map(|parameter| parameter.ty).collect::<Vec<_>>();
        if let Some(rest) = parameters.last().filter(|parameter| parameter.variadic) {
            let index = types.len() - 1;
            let array = self.types.intern(TypeKind::Array(rest.ty)).ok()?;
            types[index] = array;
            self.variadic_calls.insert(span, (index, array));
        }
        self.types.intern(TypeKind::Function { parameters: types, result }).ok()
    }

    fn direct_function_declaration(&self, callee: &Expr) -> Option<DeclarationId> {
        let resolved = match &callee.kind {
            ExprKind::Name(name) => self.names.references.get(&name.span).copied(),
            ExprKind::Member { name, .. } => self.names.member_references.get(&name.span).copied(),
            ExprKind::Group(value) => return self.direct_function_declaration(value),
            _ => None,
        }?;
        match resolved {
            ResolvedValue::Module(ModuleBinding::Declaration(declaration)) => Some(declaration),
            _ => None,
        }
    }

    fn generic_call_type(
        &mut self,
        expression: &Expr,
        callee: &Expr,
        declaration: DeclarationId,
        arguments: &[Expr],
    ) -> Option<TypeId> {
        let signature = self.signatures.get(declaration)?.clone();
        if signature.parameters.len() != arguments.len()
            || signature
                .parameters
                .iter()
                .any(|parameter| parameter.variadic || parameter.has_default)
        {
            self.mismatch(
                expression.span.start,
                "generic function argument count does not match its signature",
            );
            return None;
        }
        let parameter_count = self
            .graph
            .module(declaration.module)?
            .syntax
            .items
            .get(declaration.item_index)
            .and_then(|item| match &item.kind {
                ItemKind::Function(function) => Some(function.type_parameters.len()),
                _ => None,
            })?;
        let mut inferred = vec![None; parameter_count];
        let mut actual_types = Vec::with_capacity(arguments.len());
        for (argument, parameter) in arguments.iter().zip(&signature.parameters) {
            let actual = self.expression(argument, None)?;
            if infer_function_type_arguments(
                parameter.ty,
                actual,
                declaration,
                &mut inferred,
                self.types,
            )
            .is_err()
            {
                self.mismatch(
                    argument.span.start,
                    "could not infer generic function type arguments",
                );
                return None;
            }
            actual_types.push(actual);
        }
        if inferred.iter().any(Option::is_none) {
            self.unsupported(
                expression.span.start,
                "generic function type arguments not inferred from call arguments",
            );
            return None;
        }
        let substitution = inferred.into_iter().flatten().collect::<Vec<_>>();
        for ((argument, actual), parameter) in arguments
            .iter()
            .zip(actual_types)
            .zip(&signature.parameters)
        {
            let expected =
                substitute_function_type(parameter.ty, declaration, &substitution, self.types)?;
            self.require_assignable(argument.span.start, actual, expected);
        }
        let parameters = signature
            .parameters
            .iter()
            .map(|parameter| {
                substitute_function_type(parameter.ty, declaration, &substitution, self.types)
            })
            .collect::<Option<Vec<_>>>()?;
        let result =
            substitute_function_type(signature.result, declaration, &substitution, self.types)?;
        let result = if signature.asynchronous {
            self.types.intern(TypeKind::Task(result)).ok()?
        } else {
            result
        };
        let function_type = self
            .types
            .intern(TypeKind::Function { parameters, result })
            .ok()?;
        self.expression_types.insert(callee.span, function_type);
        Some(result)
    }

    fn apply_call_type(
        &mut self,
        expression: &Expr,
        callee_offset: usize,
        callee_type: TypeId,
        arguments: &[Expr],
    ) -> Option<TypeId> {
        let TypeKind::Function { parameters, result } = self.types.get(callee_type).ok()?.clone()
        else {
            self.mismatch(callee_offset, "called value does not have a function type");
            return None;
        };
        if parameters.len() != arguments.len() {
            self.mismatch(
                expression.span.start,
                "function argument count does not match its signature",
            );
            return None;
        }
        for (argument, parameter) in arguments.iter().zip(parameters) {
            self.expression(argument, Some(parameter));
        }
        Some(result)
    }

    fn enum_variant_constructor_type(
        &mut self,
        declaration: DeclarationId,
        variant_index: usize,
        expected: Option<TypeId>,
        arguments: &[Expr],
        byte_offset: usize,
    ) -> Option<TypeId> {
        let (type_parameter_count, variant_payload) = {
            let Some(item) = self
                .graph
                .module(declaration.module)
                .and_then(|module| module.syntax.items.get(declaration.item_index))
            else {
                self.report(
                    byte_offset,
                    SemanticDiagnosticCode::InvalidSemanticInput,
                    "enum variant declaration is outside the source graph",
                );
                return None;
            };
            let ItemKind::Enum(definition) = &item.kind else {
                self.report(
                    byte_offset,
                    SemanticDiagnosticCode::InvalidSemanticInput,
                    "enum variant identity does not refer to an enum declaration",
                );
                return None;
            };
            if definition.type_parameters.is_empty() {
                return self.enum_variant_type(declaration, variant_index, byte_offset);
            }
            let Some(variant) = definition.variants.get(variant_index) else {
                self.report(
                    byte_offset,
                    SemanticDiagnosticCode::InvalidSemanticInput,
                    "enum variant index is outside its declaration",
                );
                return None;
            };
            (definition.type_parameters.len(), variant.payload.clone())
        };
        if type_parameter_count == 0 {
            return self.enum_variant_type(declaration, variant_index, byte_offset);
        }
        let expected = match expected {
            Some(expected)
                if matches!(
                    self.types.get(expected),
                    Ok(TypeKind::Nominal {
                        declaration: expected_declaration,
                        arguments,
                    }) if *expected_declaration == declaration
                        && arguments.len() == type_parameter_count
                ) =>
            {
                expected
            }
            Some(_) => {
                self.mismatch(
                    byte_offset,
                    "generic enum variant does not match the expected enum type",
                );
                return None;
            }
            None => {
                if arguments.len() != variant_payload.len() {
                    self.mismatch(
                        byte_offset,
                        "generic enum variant payload count does not match its declaration",
                    );
                    return None;
                }
                let mut inferred = vec![None; type_parameter_count];
                for (payload, argument) in variant_payload.iter().zip(arguments) {
                    let actual = self.expression(argument, None)?;
                    let declared =
                        match self
                            .definitions
                            .lower(declaration.module, payload, self.types)
                        {
                            Ok(declared) => declared,
                            Err(error) => {
                                self.report(
                                    payload.span.start,
                                    error.diagnostic_code(),
                                    format!(
                                        "could not lower generic enum variant payload: {error:?}"
                                    ),
                                );
                                return None;
                            }
                        };
                    if collect_enum_payload_type_arguments(
                        declared,
                        actual,
                        declaration,
                        &mut inferred,
                        self.types,
                    )
                    .is_err()
                    {
                        self.mismatch(
                            argument.span.start,
                            "generic enum payloads infer conflicting type arguments",
                        );
                        return None;
                    }
                }
                let Some(inferred) = inferred.into_iter().collect::<Option<Vec<_>>>() else {
                    self.unsupported(
                        byte_offset,
                        "generic enum variant whose type parameters cannot be inferred from its payload",
                    );
                    return None;
                };
                match self.types.intern(TypeKind::Nominal {
                    declaration,
                    arguments: inferred,
                }) {
                    Ok(ty) => ty,
                    Err(error) => {
                        self.report(
                            byte_offset,
                            SemanticDiagnosticCode::ResourceLimit,
                            format!("could not construct inferred generic enum type: {error:?}"),
                        );
                        return None;
                    }
                }
            }
        };
        let payloads =
            match self
                .definitions
                .enum_variant_payloads(expected, variant_index, self.types)
            {
                Ok(payloads) => payloads.into_iter().map(|(ty, _)| ty).collect(),
                Err(error) => {
                    self.report(
                        byte_offset,
                        error.diagnostic_code(),
                        format!("could not lower generic enum variant payload: {error:?}"),
                    );
                    return None;
                }
            };
        self.types
            .intern(TypeKind::Function {
                parameters: payloads,
                result: expected,
            })
            .map(Some)
            .unwrap_or_else(|error| {
                self.report(
                    byte_offset,
                    SemanticDiagnosticCode::ResourceLimit,
                    format!("could not construct generic enum variant type: {error:?}"),
                );
                None
            })
    }

    fn array_append_type(
        &mut self,
        expression: &Expr,
        receiver: &Expr,
        binding: LocalBindingId,
        arguments: &[Expr],
    ) -> Option<TypeId> {
        if arguments.len() != 1 {
            self.report(
                expression.span.start,
                SemanticDiagnosticCode::TypeMismatch,
                "array append expects exactly one element",
            );
            return None;
        }
        if self.for_in_bindings.contains(&binding)
            || !self.mutable_locals.get(&binding).copied().unwrap_or(false)
        {
            self.report(
                receiver.span.start,
                SemanticDiagnosticCode::TypeMismatch,
                "array append requires a mutable local binding",
            );
            return None;
        }
        let receiver_type = self.expression(receiver, None)?;
        let element_type = match self.types.get(receiver_type).ok()?.clone() {
            TypeKind::Array(element) => element,
            _ => {
                self.report(
                    receiver.span.start,
                    SemanticDiagnosticCode::TypeMismatch,
                    "append receiver must be an array",
                );
                return None;
            }
        };
        self.expression(&arguments[0], Some(element_type))?;
        self.builtin(BuiltinType::Void, expression.span.start)
    }

    fn await_type(&mut self, expression: &Expr, value: &Expr) -> Option<TypeId> {
        let value_type = self.expression(value, None)?;
        if !self.asynchronous_context {
            self.report(
                expression.span.start,
                SemanticDiagnosticCode::InvalidAwaitContext,
                "await is only valid inside an async function",
            );
        }
        match self.types.get(value_type).ok()?.clone() {
            TypeKind::Task(result) => Some(result),
            _ => {
                self.report(
                    expression.span.start,
                    SemanticDiagnosticCode::AwaitNonTask,
                    "await operand must have Task<T> type",
                );
                None
            }
        }
    }

    fn require_bool(&mut self, expression: &Expr) {
        let Some(actual) = self.expression(expression, None) else {
            return;
        };
        let Some(expected) = self.builtin(BuiltinType::Bool, expression.span.start) else {
            return;
        };
        self.require_assignable(expression.span.start, actual, expected);
    }

    fn unify(
        &mut self,
        byte_offset: usize,
        left: Option<TypeId>,
        right: Option<TypeId>,
    ) -> Option<TypeId> {
        match (left, right) {
            (Some(left), Some(right)) if self.is_any(left) || self.is_any(right) => {
                self.builtin(BuiltinType::Any, byte_offset)
            }
            (Some(left), Some(right)) if self.assignable(left, right) => Some(right),
            (Some(left), Some(right)) if self.assignable(right, left) => Some(left),
            (Some(_), Some(_)) => {
                self.mismatch(byte_offset, "conditional branches have incompatible types");
                None
            }
            _ => None,
        }
    }

    fn require_assignable(&mut self, byte_offset: usize, actual: TypeId, expected: TypeId) {
        if !self.assignable(actual, expected) {
            self.mismatch(
                byte_offset,
                "expression type is not assignable to the expected type",
            );
        }
    }

    fn assignable(&self, actual: TypeId, expected: TypeId) -> bool {
        if actual == expected {
            return true;
        }
        if self.is_optional_injection(actual, expected) {
            return true;
        }
        if let (Ok(TypeKind::Nominal { declaration: concrete, .. }), Ok(TypeKind::Interface(interface))) =
            (self.types.get(actual), self.types.get(expected)) {
            for module in self.graph.modules() {
                for (index, item) in module.syntax.items.iter().enumerate() {
                    let ItemKind::Impl(implementation) = &item.kind else { continue; };
                    if module.id != self.module { continue; }
                    if self.type_roots.get(&implementation.target_type.span)
                        .and_then(|ty| self.types.get(*ty).ok()).is_some_and(|ty| matches!(ty, TypeKind::Nominal { declaration, .. } if *declaration == *concrete)) {
                        let declares_interface = implementation.interface_type.as_ref()
                            .and_then(|ty| self.type_roots.get(&ty.span).copied())
                            .and_then(|ty| self.types.get(ty).ok()) == Some(&TypeKind::Interface(*interface));
                        if !declares_interface && implementation.interface_type.is_some() { continue; }
                        let Some(interface_module) = self.graph.module(interface.module) else { continue; };
                        let Some(ItemKind::Interface(interface_definition)) = interface_module.syntax.items.get(interface.item_index).map(|item| &item.kind) else { continue; };
                        let implements_methods = interface_definition.methods.iter().all(|required| {
                            let name = interface_module.syntax.name_text(required.name);
                            let Some((method_index, method)) = implementation.methods.iter().enumerate().find(|(_, method)| module.syntax.name_text(method.name) == name) else { return false; };
                            let Some(signature) = self.signatures.get_method(crate::semantic::MethodDeclarationId { module: module.id, impl_item_index: index, method_index }) else { return false; };
                            let receiver = usize::from(method.parameters.first().is_some_and(|parameter| module.syntax.name_text(parameter.name) == "self"));
                            let Some((parameters, result)) = self.signatures.interface_method(*interface, name) else { return false; };
                            signature.result == *result
                                && signature.parameters.get(receiver..).is_some_and(|actual_parameters| actual_parameters.len() == parameters.len()
                                    && actual_parameters.iter().zip(parameters).all(|(actual, expected)| actual.ty == expected.ty))
                        });
                        if implements_methods { return true; }
                    }
                }
            }
        }
        // Gradual compatibility is a boundary on the complete expression
        // type. Do not recurse into arrays, functions, or nominal arguments:
        // that would silently introduce variance without runtime casts.
        matches!(
            self.types.get(actual),
            Ok(TypeKind::Builtin(BuiltinType::Any))
        ) || matches!(
            self.types.get(expected),
            Ok(TypeKind::Builtin(BuiltinType::Any))
        )
    }

    fn is_optional_injection(&self, actual: TypeId, expected: TypeId) -> bool {
        matches!(self.types.get(expected), Ok(TypeKind::Optional(inner)) if *inner == actual)
    }

    fn is_void(&self, ty: TypeId) -> bool {
        matches!(self.types.get(ty), Ok(TypeKind::Builtin(BuiltinType::Void)))
    }

    fn is_any(&self, ty: TypeId) -> bool {
        matches!(self.types.get(ty), Ok(TypeKind::Builtin(BuiltinType::Any)))
    }

    fn builtin(&mut self, builtin: BuiltinType, byte_offset: usize) -> Option<TypeId> {
        self.types
            .intern(TypeKind::Builtin(builtin))
            .map(Some)
            .unwrap_or_else(|error| {
                self.report(
                    byte_offset,
                    SemanticDiagnosticCode::ResourceLimit,
                    format!("could not intern builtin type: {error:?}"),
                );
                None
            })
    }

    fn unsupported(&mut self, byte_offset: usize, form: &str) {
        self.report(
            byte_offset,
            SemanticDiagnosticCode::UnsupportedTypeRule,
            format!("type checking is not implemented for {form}"),
        );
    }

    fn mismatch(&mut self, byte_offset: usize, message: &str) {
        self.report(byte_offset, SemanticDiagnosticCode::TypeMismatch, message);
    }

    fn report(
        &mut self,
        byte_offset: usize,
        code: SemanticDiagnosticCode,
        message: impl Into<String>,
    ) {
        let path = self
            .graph
            .module(self.module)
            .map_or_else(PathBuf::new, |module| module.path.clone());
        self.diagnostics.push(SemanticDiagnostic {
            path,
            byte_offset,
            code,
            message: message.into(),
        });
    }
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
struct ControlFlow {
    falls_through: bool,
    returns: bool,
    breaks: bool,
    continues: bool,
}

impl ControlFlow {
    fn fallthrough() -> Self {
        Self {
            falls_through: true,
            returns: false,
            breaks: false,
            continues: false,
        }
    }

    fn terminating() -> Self {
        Self {
            falls_through: false,
            returns: true,
            breaks: false,
            continues: false,
        }
    }

    fn union(self, other: Self) -> Self {
        Self {
            falls_through: self.falls_through || other.falls_through,
            returns: self.returns || other.returns,
            breaks: self.breaks || other.breaks,
            continues: self.continues || other.continues,
        }
    }

    fn then(self, next: Self) -> Self {
        Self {
            falls_through: self.falls_through && next.falls_through,
            returns: self.returns || (self.falls_through && next.returns),
            breaks: self.breaks || (self.falls_through && next.breaks),
            continues: self.continues || (self.falls_through && next.continues),
        }
    }
}

fn diagnostic(
    graph: &ModuleGraph,
    module: Option<ModuleId>,
    byte_offset: usize,
    code: SemanticDiagnosticCode,
    message: impl Into<String>,
) -> SemanticDiagnostic {
    SemanticDiagnostic {
        path: module
            .and_then(|id| graph.module(id))
            .map_or_else(PathBuf::new, |source| source.path.clone()),
        byte_offset,
        code,
        message: message.into(),
    }
}
