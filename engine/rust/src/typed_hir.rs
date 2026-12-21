//! Typed high-level IR owned by the replacement compiler.
//!
//! This representation copies executable syntax into resolved nodes. Every
//! expression carries its checked type and source span; every value reference
//! carries its compilation-session identity. Later CFG lowering consumes this
//! HIR and must not consult source names or repeat type checking.

use crate::checked_program::CheckedProgram;
use crate::module_graph::{HostModule, ModuleGraph, ModuleId};
use crate::semantic::{
    DeclarationId, LocalBindingId, ModuleBinding, ModuleNameResolution, ResolvedValue,
};
use crate::syntax::{
    Block, Expr, ExprKind, ItemKind, LambdaBody, MatchPattern, NumberLiteralKind, Parameter,
    PropertyName, Span, Stmt, StmtKind, TemplatePart, VariableKind,
};
use crate::types::{TypeId, TypeKind, TypeStore};
use serde::{Deserialize, Serialize};
use std::collections::HashMap;
use std::sync::Arc;

pub struct TypedProgram<'checked, 'session> {
    pub modules: Vec<TypedModule>,
    pub initialization_order: Vec<ModuleId>,
    checked: &'checked CheckedProgram<'session>,
}

impl<'checked, 'session> TypedProgram<'checked, 'session> {
    /// The checked owner keeps all session-local type identities valid.
    pub fn types(&self) -> &'checked TypeStore {
        &self.checked.module_analysis().types
    }

    pub(crate) fn type_owner(&self) -> &Arc<TypeStore> {
        &self.checked.module_analysis().types
    }

    /// Resolve a source-backed literal span without exposing the source AST to
    /// later lowering phases.
    pub fn source_text(&self, module: ModuleId, span: Span) -> Option<&str> {
        self.checked
            .graph()
            .module(module)?
            .syntax
            .source
            .get(span.start..span.end)
    }

    pub(crate) fn source_buffers(&self) -> HashMap<ModuleId, Arc<str>> {
        self.checked
            .graph()
            .modules()
            .iter()
            .map(|module| (module.id, Arc::clone(&module.syntax.source)))
            .collect()
    }

    pub(crate) fn diagnostic_function_names(&self) -> HashMap<DeclarationId, String> {
        let mut names = HashMap::new();
        for module in self.checked.graph().modules() {
            for (item_index, item) in module.syntax.items.iter().enumerate() {
                let ItemKind::Function(function) = &item.kind else {
                    continue;
                };
                if let Some(name) = module
                    .syntax
                    .source
                    .get(function.name.span.start..function.name.span.end)
                {
                    names.insert(
                        DeclarationId {
                            module: module.id,
                            item_index,
                        },
                        name.to_owned(),
                    );
                }
            }
        }
        names
    }

    pub(crate) fn host_modules(&self) -> Vec<HostModule> {
        self.checked.graph().host_modules().to_vec()
    }

    pub(crate) fn enum_variant_payload_counts(&self) -> HashMap<(DeclarationId, usize), usize> {
        let mut counts = HashMap::new();
        for module in self.checked.graph().modules() {
            for (item_index, item) in module.syntax.items.iter().enumerate() {
                let ItemKind::Enum(definition) = &item.kind else {
                    continue;
                };
                for (variant_index, variant) in definition.variants.iter().enumerate() {
                    counts.insert(
                        (
                            DeclarationId {
                                module: module.id,
                                item_index,
                            },
                            variant_index,
                        ),
                        variant.payload.len(),
                    );
                }
            }
        }
        counts
    }
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct TypedModule {
    pub module: ModuleId,
    pub initializers: Vec<TypedModuleItem>,
    pub functions: Vec<TypedFunction>,
    pub closures: Vec<TypedClosure>,
}

#[derive(Clone, Copy, Debug, Eq, Hash, PartialEq, Serialize, Deserialize)]
pub struct ClosureCodeId {
    pub module: ModuleId,
    pub span: Span,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub enum CaptureMode {
    Value,
    SharedCell,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct TypedCapture {
    pub binding: LocalBindingId,
    pub ty: TypeId,
    pub mode: CaptureMode,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct TypedClosure {
    pub code: ClosureCodeId,
    pub asynchronous: bool,
    pub parameters: Vec<TypedParameter>,
    pub result: TypeId,
    pub captures: Vec<TypedCapture>,
    pub body: TypedClosureBody,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub enum TypedClosureBody {
    Block(TypedBlock),
    Expression(TypedExpr),
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub enum TypedModuleItem {
    Constant {
        declaration: DeclarationId,
        ty: TypeId,
        value: crate::constant_analysis::ConstantValue,
    },
    Variable {
        declaration: DeclarationId,
        kind: VariableKind,
        ty: TypeId,
        initializer: TypedExpr,
    },
    Statement(TypedStmt),
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct TypedFunction {
    pub declaration: DeclarationId,
    pub method: Option<crate::semantic::MethodDeclarationId>,
    pub implementation_target: Option<DeclarationId>,
    pub implementation_interface: Option<DeclarationId>,
    pub method_name: Option<String>,
    pub asynchronous: bool,
    pub parameters: Vec<TypedParameter>,
    pub defaults: Vec<(LocalBindingId, TypedExpr)>,
    pub result: TypeId,
    pub body: TypedBlock,
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct TypedParameter {
    pub binding: LocalBindingId,
    pub ty: TypeId,
    pub mutable: bool,
    pub variadic: bool,
    #[serde(default)]
    pub has_default: bool,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct TypedBlock {
    pub span: Span,
    pub statements: Vec<TypedStmt>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct TypedStmt {
    pub span: Span,
    pub kind: TypedStmtKind,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub enum TypedStmtKind {
    Block(TypedBlock),
    Variable {
        binding: LocalBindingId,
        kind: VariableKind,
        ty: TypeId,
        initializer: Option<TypedExpr>,
    },
    Expression(TypedExpr),
    If {
        binding: Option<(LocalBindingId, TypeId)>,
        condition: TypedExpr,
        then_branch: TypedBlock,
        else_branch: Option<Box<TypedStmt>>,
    },
    While {
        condition: TypedExpr,
        body: TypedBlock,
    },
    For {
        initializer: Option<Box<TypedStmt>>,
        condition: Option<TypedExpr>,
        update: Option<TypedExpr>,
        body: TypedBlock,
    },
    ForRange {
        binding: LocalBindingId,
        start: TypedExpr,
        end: TypedExpr,
        inclusive: bool,
        body: TypedBlock,
    },
    ForEach {
        binding: LocalBindingId,
        iterable: TypedExpr,
        element_type: TypeId,
        body: TypedBlock,
    },
    Match {
        value: TypedExpr,
        declaration: DeclarationId,
        arms: Vec<TypedMatchArm>,
    },
    Return(Option<TypedExpr>),
    Break,
    Continue,
    Throw(TypedExpr),
    Try { body: TypedBlock, catches: Vec<TypedCatch> },
    Defer(TypedBlock),
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct TypedCatch {
    pub filter: Option<TypeId>,
    pub binding: Option<(LocalBindingId, TypeId)>,
    pub body: TypedBlock,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct TypedMatchArm<T = TypedBlock> {
    pub pattern: TypedMatchPattern,
    pub body: T,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub enum TypedMatchPattern {
    Wildcard,
    EnumVariant {
        variant_index: usize,
        payload: Vec<Option<TypedMatchBinding>>,
    },
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct TypedMatchBinding {
    pub binding: LocalBindingId,
    pub ty: TypeId,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct TypedExpr {
    pub span: Span,
    pub ty: TypeId,
    pub kind: TypedExprKind,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct TypedPlacePath {
    pub root: TypedPlaceRoot,
    pub root_type: TypeId,
    pub projections: Vec<TypedPlaceProjection>,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum TypedPlaceRoot {
    Local(LocalBindingId),
    Global(DeclarationId),
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub enum TypedPlaceProjection {
    ArrayIndex {
        index: Box<TypedExpr>,
        owner_type: TypeId,
        value_type: TypeId,
    },
    StructField {
        name: String,
        field_index: usize,
        owner_type: TypeId,
        value_type: TypeId,
    },
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub enum TypedExprKind {
    ResolvedValue(ResolvedValue),
    Group(Box<TypedExpr>),
    OptionalWrap(Box<TypedExpr>),
    OptionalUnwrap(Box<TypedExpr>),
    IntegerLiteral(String),
    FloatLiteral(String),
    StringLiteral(String),
    Template(Vec<TypedTemplatePart>),
    BooleanLiteral(bool),
    NullLiteral,
    UndefinedLiteral,
    Array(Vec<TypedExpr>),
    Object(Vec<(String, TypedExpr)>),
    MakeStruct {
        declaration: DeclarationId,
        fields: Vec<(String, usize, TypedExpr)>,
    },
    Unary {
        operator: String,
        operand: Box<TypedExpr>,
    },
    Binary {
        operator: String,
        left: Box<TypedExpr>,
        right: Box<TypedExpr>,
    },
    Assign {
        operator: String,
        binding: LocalBindingId,
        value: Box<TypedExpr>,
    },
    GlobalAssign {
        declaration: DeclarationId,
        operator: String,
        value: Box<TypedExpr>,
    },
    PostfixUpdate {
        binding: LocalBindingId,
        operator: String,
    },
    ArrayPostfixUpdate {
        binding: LocalBindingId,
        index: Box<TypedExpr>,
        operator: String,
    },
    StructPostfixUpdate {
        binding: LocalBindingId,
        name: String,
        field_index: usize,
        operator: String,
    },
    ProjectedAssign {
        place: TypedPlacePath,
        operator: String,
        value: Box<TypedExpr>,
    },
    ProjectedUpdate {
        place: TypedPlacePath,
        operator: String,
        prefix: bool,
    },
    ArrayAppend {
        binding: LocalBindingId,
        value: Box<TypedExpr>,
    },
    ArraySet {
        binding: LocalBindingId,
        operator: String,
        index: Box<TypedExpr>,
        value: Box<TypedExpr>,
    },
    StructSet {
        binding: LocalBindingId,
        operator: String,
        name: String,
        field_index: usize,
        value: Box<TypedExpr>,
    },
    Call {
        callee: Box<TypedExpr>,
        arguments: Vec<TypedExpr>,
    },
    InterfaceCall {
        direct_method: Option<crate::semantic::MethodDeclarationId>,
        interface: Option<DeclarationId>,
        implementation_target: Option<DeclarationId>,
        method: String,
        receiver: Box<TypedExpr>,
        arguments: Vec<TypedExpr>,
    },
    CallableNarrow(Box<TypedExpr>),
    CheckedCast(Box<TypedExpr>),
    MakeClosure {
        code: ClosureCodeId,
        captures: Vec<TypedCapture>,
    },
    Index {
        receiver: Box<TypedExpr>,
        index: Box<TypedExpr>,
    },
    ArrayLength(Box<TypedExpr>),
    StructField {
        receiver: Box<TypedExpr>,
        name: String,
        field_index: usize,
    },
    Await(Box<TypedExpr>),
    Match {
        value: Box<TypedExpr>,
        declaration: DeclarationId,
        arms: Vec<TypedMatchArm<TypedExpr>>,
    },
    Conditional {
        condition: Box<TypedExpr>,
        then_value: Box<TypedExpr>,
        else_value: Box<TypedExpr>,
    },
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub enum TypedTemplatePart {
    Text(Span),
    Expression(TypedExpr),
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum TypedHirError {
    MissingModuleFacts,
    MissingFunctionSignature,
    MissingLocalBinding,
    MissingLocalType,
    MissingExpressionType,
    MissingValueResolution,
    UnsupportedCheckedForm,
}

/// Lower every checked named function to a resolved, typed high-level form.
///
/// This is an explicit compiler phase, not the executable CFG yet. It fails
/// closed when checked syntax has no HIR rule so the eventual CFG/backend path
/// cannot silently fall back to source interpretation.
pub fn lower_checked_program<'checked, 'session>(
    checked: &'checked CheckedProgram<'session>,
) -> Result<TypedProgram<'checked, 'session>, TypedHirError> {
    let mut modules = Vec::with_capacity(checked.graph().modules().len());
    for module in checked.graph().modules() {
        let index = module.id.index();
        let names = checked
            .module_analysis()
            .value_names
            .get(index)
            .filter(|names| names.module == module.id)
            .ok_or(TypedHirError::MissingModuleFacts)?;
        let body = checked
            .body_analysis()
            .modules
            .get(index)
            .filter(|body| body.module == module.id)
            .ok_or(TypedHirError::MissingModuleFacts)?;
        let mut lowerer = Lowerer {
            module: module.id,
            graph: checked.graph(),
            source: &module.syntax.source,
            names,
            body,
            type_roots: &checked.module_analysis().lowered_type_roots[index],
            types: &checked.module_analysis().types,
            closures: Vec::new(),
        };
        let mut initializers = Vec::new();
        let mut functions = Vec::new();
        for (item_index, item) in module.syntax.items.iter().enumerate() {
            match &item.kind {
                ItemKind::Function(function) => {
                    let declaration = DeclarationId {
                        module: module.id,
                        item_index,
                    };
                    let signature = checked
                        .module_analysis()
                        .function_signatures
                        .get(declaration)
                        .ok_or(TypedHirError::MissingFunctionSignature)?;
                    if signature.parameters.len() != function.parameters.len() {
                        return Err(TypedHirError::MissingFunctionSignature);
                    }
                    let parameters = function
                        .parameters
                        .iter()
                        .zip(&signature.parameters)
                        .map(|(parameter, signature)| {
                            let binding = names
                                .locals
                                .get(&parameter.name.span)
                                .copied()
                                .ok_or(TypedHirError::MissingLocalBinding)?;
                            Ok(TypedParameter {
                                binding,
                                ty: if signature.variadic {
                                    *body.local_types.get(&binding).ok_or(TypedHirError::MissingLocalType)?
                                } else {
                                    signature.ty
                                },
                                mutable: parameter.mutable,
                                variadic: signature.variadic,
                                has_default: signature.has_default,
                            })
                        })
                        .collect::<Result<Vec<_>, _>>()?;
                    functions.push(TypedFunction {
                        declaration,
                        method: None,
                        implementation_target: None,
                        implementation_interface: None,
                        method_name: None,
                        asynchronous: function.asynchronous,
                        parameters,
                        defaults: lowerer.parameter_defaults(&function.parameters)?,
                        result: signature.result,
                        body: lowerer.block(&function.body)?,
                    });
                }
                ItemKind::Impl(implementation) => {
                    let concrete_type = checked.module_analysis().lowered_type_roots[index]
                        .get(&implementation.target_type.span).copied()
                        .ok_or(TypedHirError::MissingLocalType)?;
                    let TypeKind::Nominal { declaration: concrete_declaration, .. } = checked.module_analysis().types.get(concrete_type)
                        .map_err(|_| TypedHirError::UnsupportedCheckedForm)? else {
                        return Err(TypedHirError::UnsupportedCheckedForm);
                    };
                    let implementation_interface = implementation.interface_type.as_ref()
                        .and_then(|ty| checked.module_analysis().lowered_type_roots[index].get(&ty.span).copied())
                        .and_then(|ty| match checked.module_analysis().types.get(ty).ok()? {
                            TypeKind::Interface(declaration) => Some(*declaration), _ => None,
                        });
                    for (method_index, function) in implementation.methods.iter().enumerate() {
                        let method = crate::semantic::MethodDeclarationId { module: module.id, impl_item_index: item_index, method_index };
                        let signature = checked.module_analysis().function_signatures.get_method(method)
                            .ok_or(TypedHirError::MissingFunctionSignature)?;
                        let mut parameters = function.parameters.iter().zip(&signature.parameters)
                            .map(|(parameter, signature)| {
                                let binding = names.locals.get(&parameter.name.span).copied()
                                    .ok_or(TypedHirError::MissingLocalBinding)?;
                                let ty = if signature.variadic {
                                    *body.local_types.get(&binding).ok_or(TypedHirError::MissingLocalType)?
                                } else {
                                    signature.ty
                                };
                                Ok(TypedParameter { binding, ty, mutable: parameter.mutable, variadic: signature.variadic, has_default: signature.has_default })
                            }).collect::<Result<Vec<_>, TypedHirError>>()?;
                        if !function.parameters.iter().any(|parameter| module.syntax.name_text(parameter.name) == "self") {
                            parameters.insert(0, TypedParameter {
                                binding: names.locals.get(&function.name.span).copied().ok_or(TypedHirError::MissingLocalBinding)?,
                                ty: concrete_type,
                                mutable: false,
                                variadic: false,
                                has_default: false,
                            });
                        }
                        functions.push(TypedFunction {
                            declaration: DeclarationId { module: module.id, item_index }, method: Some(method),
                            implementation_target: Some(*concrete_declaration), implementation_interface,
                            method_name: Some(module.syntax.name_text(function.name).to_owned()),
                            asynchronous: function.asynchronous, parameters, result: signature.result,
                            defaults: lowerer.parameter_defaults(&function.parameters)?,
                            body: lowerer.block(&function.body)?,
                        });
                    }
                    let _ = concrete_declaration;
                }
                ItemKind::Variable(variable) => {
                    let declaration = DeclarationId {
                        module: module.id,
                        item_index,
                    };
                    let ty = checked
                        .module_analysis()
                        .module_values
                        .get(&declaration)
                        .copied()
                        .ok_or(TypedHirError::MissingLocalType)?;
                    if variable.kind == VariableKind::Constant {
                        initializers.push(TypedModuleItem::Constant {
                            declaration,
                            ty,
                            value: checked
                                .body_analysis()
                                .constants
                                .get(&declaration)
                                .cloned()
                                .ok_or(TypedHirError::UnsupportedCheckedForm)?,
                        });
                    } else {
                        let initializer = variable
                            .initializer
                            .as_ref()
                            .ok_or(TypedHirError::UnsupportedCheckedForm)?;
                        initializers.push(TypedModuleItem::Variable {
                            declaration,
                            kind: variable.kind,
                            ty,
                            initializer: lowerer.expression(initializer)?,
                        });
                    }
                }
                ItemKind::TopLevel(statement) => {
                    initializers.push(TypedModuleItem::Statement(lowerer.statement(statement)?));
                }
                ItemKind::Import(_)
                | ItemKind::Struct(_)
                | ItemKind::Enum(_)
                | ItemKind::Interface(_)
                | ItemKind::Impl(_)
                | ItemKind::TypeAlias(_) => {}
            }
        }
        modules.push(TypedModule {
            module: module.id,
            initializers,
            functions,
            closures: lowerer.closures,
        });
    }
    Ok(TypedProgram {
        modules,
        initialization_order: checked.initialization_order().to_vec(),
        checked,
    })
}

struct Lowerer<'a> {
    module: ModuleId,
    graph: &'a ModuleGraph,
    source: &'a str,
    names: &'a ModuleNameResolution,
    body: &'a crate::body_analysis::ModuleBodyAnalysis,
    type_roots: &'a HashMap<Span, TypeId>,
    types: &'a TypeStore,
    closures: Vec<TypedClosure>,
}

impl Lowerer<'_> {
    fn struct_field_index(&self, owner_type: TypeId, name: &str) -> Result<usize, TypedHirError> {
        let TypeKind::Nominal { declaration, .. } = self
            .types
            .get(owner_type)
            .map_err(|_| TypedHirError::UnsupportedCheckedForm)?
        else {
            return Err(TypedHirError::UnsupportedCheckedForm);
        };
        let module = self
            .graph
            .module(declaration.module)
            .ok_or(TypedHirError::UnsupportedCheckedForm)?;
        let Some(ItemKind::Struct(definition)) = module
            .syntax
            .items
            .get(declaration.item_index)
            .map(|item| &item.kind)
        else {
            return Err(TypedHirError::UnsupportedCheckedForm);
        };
        definition
            .fields
            .iter()
            .position(|field| {
                module
                    .syntax
                    .source
                    .get(field.name.span.start..field.name.span.end)
                    == Some(name)
            })
            .ok_or(TypedHirError::UnsupportedCheckedForm)
    }

    fn place_path(&mut self, expression: &Expr) -> Result<Option<TypedPlacePath>, TypedHirError> {
        fn collect<'a>(expression: &'a Expr, projections: &mut Vec<&'a Expr>) -> bool {
            match &expression.kind {
                ExprKind::Name(_) => true,
                ExprKind::Index { receiver, .. }
                | ExprKind::Member {
                    receiver,
                    optional: false,
                    scoped: false,
                    ..
                } => {
                    if !collect(receiver, projections) {
                        return false;
                    }
                    projections.push(expression);
                    true
                }
                _ => false,
            }
        }

        let mut source_projections = Vec::new();
        if !collect(expression, &mut source_projections) || source_projections.is_empty() {
            return Ok(None);
        }
        let mut root = expression;
        while let ExprKind::Index { receiver, .. }
        | ExprKind::Member {
            receiver,
            optional: false,
            scoped: false,
            ..
        } = &root.kind
        {
            root = receiver;
        }
        let ExprKind::Name(name) = &root.kind else {
            return Ok(None);
        };
        let root_span = root.span;
        let resolved = self
            .names
            .references
            .get(&name.span)
            .copied()
            .ok_or(TypedHirError::MissingValueResolution)?;
        let root = match resolved {
            ResolvedValue::Local(binding) => TypedPlaceRoot::Local(binding),
            ResolvedValue::Module(ModuleBinding::Declaration(declaration)) => {
                TypedPlaceRoot::Global(declaration)
            }
            _ => return Ok(None),
        };
        if source_projections.len() == 1 && matches!(root, TypedPlaceRoot::Local(_)) {
            return Ok(None);
        }
        let root_type = self
            .body
            .expression_types
            .get(&root_span)
            .copied()
            .ok_or(TypedHirError::MissingExpressionType)?;

        let mut projections = Vec::with_capacity(source_projections.len());
        for projection in source_projections {
            let receiver_span = match &projection.kind {
                ExprKind::Index { receiver, .. } | ExprKind::Member { receiver, .. } => {
                    receiver.span
                }
                _ => return Err(TypedHirError::UnsupportedCheckedForm),
            };
            let owner_type = self
                .body
                .expression_types
                .get(&receiver_span)
                .copied()
                .ok_or(TypedHirError::MissingExpressionType)?;
            let value_type = self
                .body
                .expression_types
                .get(&projection.span)
                .copied()
                .ok_or(TypedHirError::MissingExpressionType)?;
            match &projection.kind {
                ExprKind::Index { index, .. } => {
                    projections.push(TypedPlaceProjection::ArrayIndex {
                        index: Box::new(self.expression(index)?),
                        owner_type,
                        value_type,
                    })
                }
                ExprKind::Member { name, .. } => {
                    let field_name = self
                        .source
                        .get(name.span.start..name.span.end)
                        .ok_or(TypedHirError::UnsupportedCheckedForm)?
                        .to_owned();
                    projections.push(TypedPlaceProjection::StructField {
                        field_index: self.struct_field_index(owner_type, &field_name)?,
                        name: field_name,
                        owner_type,
                        value_type,
                    });
                }
                _ => return Err(TypedHirError::UnsupportedCheckedForm),
            }
        }
        Ok(Some(TypedPlacePath {
            root,
            root_type,
            projections,
        }))
    }

    fn closure(
        &mut self,
        expression: &Expr,
        asynchronous: bool,
        parameters: &[Parameter],
        body: &LambdaBody,
        ty: TypeId,
    ) -> Result<(ClosureCodeId, Vec<TypedCapture>), TypedHirError> {
        let TypeKind::Function {
            parameters: parameter_types,
            result: function_result,
        } = self
            .types
            .get(ty)
            .map_err(|_| TypedHirError::UnsupportedCheckedForm)?
        else {
            return Err(TypedHirError::UnsupportedCheckedForm);
        };
        let result = if asynchronous {
            match self
                .types
                .get(*function_result)
                .map_err(|_| TypedHirError::UnsupportedCheckedForm)?
            {
                TypeKind::Task(result) => *result,
                _ => return Err(TypedHirError::UnsupportedCheckedForm),
            }
        } else {
            *function_result
        };
        if parameters.len() != parameter_types.len() {
            return Err(TypedHirError::UnsupportedCheckedForm);
        }

        let typed_parameters = parameters
            .iter()
            .zip(parameter_types)
            .map(|(parameter, ty)| {
                if parameter.default.is_some() || parameter.variadic {
                    return Err(TypedHirError::UnsupportedCheckedForm);
                }
                let binding = self
                    .names
                    .locals
                    .get(&parameter.name.span)
                    .copied()
                    .ok_or(TypedHirError::MissingLocalBinding)?;
                Ok(TypedParameter {
                    binding,
                    ty: *ty,
                    mutable: parameter.mutable,
                    variadic: false,
                    has_default: false,
                })
            })
            .collect::<Result<Vec<_>, _>>()?;

        let mut bindings = self
            .names
            .closure_captures
            .get(&expression.span)
            .ok_or(TypedHirError::UnsupportedCheckedForm)?
            .clone();
        bindings.sort_unstable();
        bindings.dedup();
        let captures = bindings
            .iter()
            .map(|binding| {
                Ok(TypedCapture {
                    binding: *binding,
                    ty: self
                        .body
                        .local_types
                        .get(binding)
                        .copied()
                        .ok_or(TypedHirError::MissingLocalType)?,
                    mode: if self
                        .body
                        .local_mutability
                        .get(binding)
                        .copied()
                        .unwrap_or(false)
                    {
                        CaptureMode::SharedCell
                    } else {
                        CaptureMode::Value
                    },
                })
            })
            .collect::<Result<Vec<_>, TypedHirError>>()?;

        let code = ClosureCodeId {
            module: self.module,
            span: expression.span,
        };
        let closure_body = match body {
            LambdaBody::Block(block) => TypedClosureBody::Block(self.block(block)?),
            LambdaBody::Expression(value) => TypedClosureBody::Expression(self.expression(value)?),
        };
        self.closures.push(TypedClosure {
            code,
            asynchronous,
            parameters: typed_parameters,
            result,
            captures: captures.clone(),
            body: closure_body,
        });
        Ok((code, captures))
    }

    fn block(&mut self, block: &Block) -> Result<TypedBlock, TypedHirError> {
        Ok(TypedBlock {
            span: block.span,
            statements: block
                .statements
                .iter()
                .map(|statement| self.statement(statement))
                .collect::<Result<_, _>>()?,
        })
    }

    fn statement(&mut self, statement: &Stmt) -> Result<TypedStmt, TypedHirError> {
        let kind = match &statement.kind {
            StmtKind::Block(block) => TypedStmtKind::Block(self.block(block)?),
            StmtKind::Variable(variable) => {
                if &self.source[variable.name.span.start..variable.name.span.end] == "_" {
                    match variable.initializer.as_ref() {
                        Some(initializer) => {
                            TypedStmtKind::Expression(self.expression(initializer)?)
                        }
                        None => TypedStmtKind::Block(TypedBlock {
                            span: statement.span,
                            statements: Vec::new(),
                        }),
                    }
                } else {
                    let binding = self
                        .names
                        .locals
                        .get(&variable.name.span)
                        .copied()
                        .ok_or(TypedHirError::MissingLocalBinding)?;
                    let ty = self
                        .body
                        .local_types
                        .get(&binding)
                        .copied()
                        .ok_or(TypedHirError::MissingLocalType)?;
                    TypedStmtKind::Variable {
                        binding,
                        kind: variable.kind,
                        ty,
                        initializer: variable
                            .initializer
                            .as_ref()
                            .map(|expr| self.expression(expr))
                            .transpose()?,
                    }
                }
            }
            StmtKind::Expression(expression) => {
                TypedStmtKind::Expression(self.expression(expression)?)
            }
            StmtKind::If {
                binding,
                condition,
                then_branch,
                else_branch,
            } => TypedStmtKind::If {
                binding: binding.map(|name| {
                    let local = *self.names.locals.get(&name.span)
                        .ok_or(TypedHirError::MissingLocalBinding)?;
                    let ty = *self.body.local_types.get(&local)
                        .ok_or(TypedHirError::MissingLocalType)?;
                    Ok((local, ty))
                }).transpose()?,
                condition: self.expression(condition)?,
                then_branch: self.block(then_branch)?,
                else_branch: else_branch
                    .as_deref()
                    .map(|statement| self.statement(statement).map(Box::new))
                    .transpose()?,
            },
            StmtKind::While { condition, body } => TypedStmtKind::While {
                condition: self.expression(condition)?,
                body: self.block(body)?,
            },
            StmtKind::For {
                initializer,
                condition,
                update,
                body,
            } => TypedStmtKind::For {
                initializer: initializer
                    .as_deref()
                    .map(|statement| self.statement(statement).map(Box::new))
                    .transpose()?,
                condition: condition
                    .as_ref()
                    .map(|expression| self.expression(expression))
                    .transpose()?,
                update: update
                    .as_ref()
                    .map(|expression| self.expression(expression))
                    .transpose()?,
                body: self.block(body)?,
            },
            StmtKind::ForEach { binding, iterable, body } => {
                let binding = self.names.locals.get(&binding.span).copied()
                    .ok_or(TypedHirError::MissingLocalBinding)?;
                if let Some((start, end, inclusive)) = iterable.range_bounds() {
                    TypedStmtKind::ForRange {
                        binding,
                        start: self.expression(start)?,
                        end: self.expression(end)?,
                        inclusive,
                        body: self.block(body)?,
                    }
                } else {
                    TypedStmtKind::ForEach {
                        binding,
                        iterable: self.expression(iterable)?,
                        element_type: *self.body.local_types.get(&binding)
                            .ok_or(TypedHirError::MissingLocalType)?,
                        body: self.block(body)?,
                    }
                }
            }
            StmtKind::Match { value, arms } => {
                let (value, declaration, arms) = self.match_arms(value, arms, Self::block)?;
                TypedStmtKind::Match { value, declaration, arms }
            }
            StmtKind::Return(value) => TypedStmtKind::Return(
                value
                    .as_ref()
                    .map(|expression| self.expression(expression))
                    .transpose()?,
            ),
            StmtKind::Break => TypedStmtKind::Break,
            StmtKind::Continue => TypedStmtKind::Continue,
            StmtKind::Throw(expression) => TypedStmtKind::Throw(self.expression(expression)?),
            StmtKind::Try { body, catches } => TypedStmtKind::Try {
                body: self.block(body)?,
                catches: catches.iter().map(|clause| {
                    let filter = clause.ty.as_ref().map(|ty| {
                        self.type_roots.get(&ty.span).copied().ok_or(TypedHirError::MissingLocalType)
                    }).transpose()?;
                    let binding = clause.name.map(|name| {
                        let binding = self.names.locals.get(&name.span).copied()
                            .ok_or(TypedHirError::MissingLocalBinding)?;
                        let ty = *self.body.local_types.get(&binding).ok_or(TypedHirError::MissingLocalType)?;
                        Ok::<_, TypedHirError>((binding, ty))
                    }).transpose()?;
                    Ok::<_, TypedHirError>(TypedCatch { filter, binding, body: self.block(&clause.body)? })
                }).collect::<Result<_, _>>()?,
            },
            StmtKind::Defer(block) => TypedStmtKind::Defer(self.block(block)?),
        };
        Ok(TypedStmt {
            span: statement.span,
            kind,
        })
    }

    fn match_arms<T, U>(
        &mut self,
        value: &Expr,
        arms: &[crate::syntax::MatchArm<T>],
        lower: impl Fn(&mut Self, &T) -> Result<U, TypedHirError>,
    ) -> Result<(TypedExpr, DeclarationId, Vec<TypedMatchArm<U>>), TypedHirError> {
        let value = self.expression(value)?;
        let TypeKind::Nominal { declaration, .. } = self
            .types
            .get(value.ty)
            .map_err(|_| TypedHirError::UnsupportedCheckedForm)?
        else {
            return Err(TypedHirError::UnsupportedCheckedForm);
        };
        let mut typed_arms = Vec::with_capacity(arms.len());
        for arm in arms {
            let pattern = match &arm.pattern {
                MatchPattern::Wildcard(_) => TypedMatchPattern::Wildcard,
                MatchPattern::EnumVariant {
                    variant, payload, ..
                } => {
                    let (pattern_declaration, variant_index) = self
                        .names
                        .enum_match_variants
                        .get(&variant.span)
                        .copied()
                        .ok_or(TypedHirError::MissingValueResolution)?;
                    if pattern_declaration != *declaration {
                        return Err(TypedHirError::UnsupportedCheckedForm);
                    }
                    let typed_payload = payload
                        .iter()
                        .map(|name| {
                            name.map(|name| {
                                let binding = self
                                    .names
                                    .locals
                                    .get(&name.span)
                                    .copied()
                                    .ok_or(TypedHirError::MissingLocalBinding)?;
                                let ty = self
                                    .body
                                    .local_types
                                    .get(&binding)
                                    .copied()
                                    .ok_or(TypedHirError::MissingLocalType)?;
                                Ok(TypedMatchBinding { binding, ty })
                            })
                            .transpose()
                        })
                        .collect::<Result<Vec<_>, TypedHirError>>()?;
                    TypedMatchPattern::EnumVariant {
                        variant_index,
                        payload: typed_payload,
                    }
                }
            };
            typed_arms.push(TypedMatchArm {
                pattern,
                body: lower(self, &arm.body)?,
            });
        }
        Ok((value, *declaration, typed_arms))
    }

    fn parameter_defaults(&mut self, parameters: &[Parameter]) -> Result<Vec<(LocalBindingId, TypedExpr)>, TypedHirError> {
        parameters.iter().filter_map(|parameter| parameter.default.as_ref().map(|value| (parameter, value)))
            .map(|(parameter, value)| {
                let binding = self.names.locals.get(&parameter.name.span).copied()
                    .ok_or(TypedHirError::MissingLocalBinding)?;
                Ok((binding, self.expression(value)?))
            }).collect()
    }

    fn call_arguments(&mut self, span: Span, arguments: &[Expr]) -> Result<Vec<TypedExpr>, TypedHirError> {
        let mut values = arguments.iter().map(|argument| self.expression(argument))
            .collect::<Result<Vec<_>, _>>()?;
        if let Some(&(fixed, ty)) = self.body.variadic_calls.get(&span) {
            let tail = values.split_off(fixed);
            values.push(TypedExpr { span, ty, kind: TypedExprKind::Array(tail) });
        }
        Ok(values)
    }

    fn expression(&mut self, expression: &Expr) -> Result<TypedExpr, TypedHirError> {
        let target_type = self
            .body
            .expression_types
            .get(&expression.span)
            .copied()
            .ok_or(TypedHirError::MissingExpressionType)?;
        let span = expression.span;
        let ty = self.body.optional_injections.get(&span).copied().unwrap_or(target_type);
        let kind = match &expression.kind {
            ExprKind::Name(name) => TypedExprKind::ResolvedValue(
                self.names
                    .references
                    .get(&name.span)
                    .copied()
                    .ok_or(TypedHirError::MissingValueResolution)?,
            ),
            ExprKind::Group(inner) => TypedExprKind::Group(Box::new(self.expression(inner)?)),
            ExprKind::Number { kind, source } => match kind {
                NumberLiteralKind::Integer => TypedExprKind::IntegerLiteral(source.clone()),
                NumberLiteralKind::Float => TypedExprKind::FloatLiteral(source.clone()),
            },
            ExprKind::String(value) => TypedExprKind::StringLiteral(value.clone()),
            ExprKind::Template(parts) => TypedExprKind::Template(
                parts
                    .iter()
                    .map(|part| match part {
                        TemplatePart::Text(span) => Ok(TypedTemplatePart::Text(*span)),
                        TemplatePart::Expression(expression) => {
                            Ok(TypedTemplatePart::Expression(self.expression(expression)?))
                        }
                    })
                    .collect::<Result<_, TypedHirError>>()?,
            ),
            ExprKind::Bool(value) => TypedExprKind::BooleanLiteral(*value),
            ExprKind::Null => TypedExprKind::NullLiteral,
            ExprKind::Undefined => TypedExprKind::UndefinedLiteral,
            ExprKind::Array(elements) => TypedExprKind::Array(
                elements
                    .iter()
                    .map(|element| self.expression(element))
                    .collect::<Result<_, _>>()?,
            ),
            ExprKind::Object(properties) => TypedExprKind::Object(
                properties
                    .iter()
                    .map(|(name, value)| {
                        let name = match name {
                            PropertyName::Identifier(name) => {
                                self.source[name.span.start..name.span.end].to_owned()
                            }
                            PropertyName::String(name) => name.clone(),
                        };
                        Ok((name, self.expression(value)?))
                    })
                    .collect::<Result<_, TypedHirError>>()?,
            ),
            ExprKind::Unary {
                operator,
                operand,
                prefix,
            } if matches!(operator.as_str(), "++" | "--") => {
                if let Some(place) = self.place_path(operand)? {
                    TypedExprKind::ProjectedUpdate {
                        place,
                        operator: operator.clone(),
                        prefix: *prefix,
                    }
                } else {
                    let (binding, index, member) = match &operand.kind {
                        crate::syntax::ExprKind::Name(name) => {
                            let Some(ResolvedValue::Local(binding)) =
                                self.names.references.get(&name.span).copied()
                            else {
                                return Err(TypedHirError::UnsupportedCheckedForm);
                            };
                            (binding, None, None)
                        }
                        crate::syntax::ExprKind::Index { receiver, index } => {
                            let crate::syntax::ExprKind::Name(receiver_name) = &receiver.kind
                            else {
                                return Err(TypedHirError::UnsupportedCheckedForm);
                            };
                            let Some(ResolvedValue::Local(binding)) =
                                self.names.references.get(&receiver_name.span).copied()
                            else {
                                return Err(TypedHirError::UnsupportedCheckedForm);
                            };
                            (binding, Some(self.expression(index)?), None)
                        }
                        crate::syntax::ExprKind::Member {
                            receiver,
                            name,
                            optional: false,
                            scoped: false,
                        } => {
                            let crate::syntax::ExprKind::Name(receiver_name) = &receiver.kind
                            else {
                                return Err(TypedHirError::UnsupportedCheckedForm);
                            };
                            let Some(ResolvedValue::Local(binding)) =
                                self.names.references.get(&receiver_name.span).copied()
                            else {
                                return Err(TypedHirError::UnsupportedCheckedForm);
                            };
                            let member = self
                                .source
                                .get(name.span.start..name.span.end)
                                .ok_or(TypedHirError::UnsupportedCheckedForm)?
                                .to_owned();
                            let owner_type = self
                                .body
                                .expression_types
                                .get(&receiver.span)
                                .copied()
                                .ok_or(TypedHirError::MissingExpressionType)?;
                            let field_index = self.struct_field_index(owner_type, &member)?;
                            (binding, None, Some((member, field_index)))
                        }
                        _ => return Err(TypedHirError::UnsupportedCheckedForm),
                    };
                    if *prefix {
                        let one = match self
                            .types
                            .get(ty)
                            .map_err(|_| TypedHirError::UnsupportedCheckedForm)?
                        {
                            TypeKind::Builtin(crate::types::BuiltinType::Int) => {
                                TypedExprKind::IntegerLiteral("1".to_owned())
                            }
                            TypeKind::Builtin(crate::types::BuiltinType::Float) => {
                                TypedExprKind::FloatLiteral("1.0".to_owned())
                            }
                            _ => return Err(TypedHirError::UnsupportedCheckedForm),
                        };
                        if let Some(index) = index {
                            TypedExprKind::ArraySet {
                                binding,
                                operator: if operator == "++" { "+=" } else { "-=" }.to_owned(),
                                index: Box::new(index),
                                value: Box::new(TypedExpr {
                                    span: operand.span,
                                    ty,
                                    kind: one,
                                }),
                            }
                        } else if let Some((name, field_index)) = member {
                            TypedExprKind::StructSet {
                                binding,
                                operator: if operator == "++" { "+=" } else { "-=" }.to_owned(),
                                name,
                                field_index,
                                value: Box::new(TypedExpr {
                                    span: operand.span,
                                    ty,
                                    kind: one,
                                }),
                            }
                        } else {
                            TypedExprKind::Assign {
                                operator: if operator == "++" { "+=" } else { "-=" }.to_owned(),
                                binding,
                                value: Box::new(TypedExpr {
                                    span: operand.span,
                                    ty,
                                    kind: one,
                                }),
                            }
                        }
                    } else {
                        if let Some(index) = index {
                            TypedExprKind::ArrayPostfixUpdate {
                                binding,
                                index: Box::new(index),
                                operator: operator.clone(),
                            }
                        } else if let Some((name, field_index)) = member {
                            TypedExprKind::StructPostfixUpdate {
                                binding,
                                name,
                                field_index,
                                operator: operator.clone(),
                            }
                        } else {
                            TypedExprKind::PostfixUpdate {
                                binding,
                                operator: operator.clone(),
                            }
                        }
                    }
                }
            }
            ExprKind::Unary {
                operator, operand, ..
            } => TypedExprKind::Unary {
                operator: operator.clone(),
                operand: Box::new(self.expression(operand)?),
            },
            ExprKind::Binary {
                operator,
                left,
                right,
            } => TypedExprKind::Binary {
                operator: operator.clone(),
                left: Box::new(self.expression(left)?),
                right: Box::new(self.expression(right)?),
            },
            ExprKind::Assign {
                operator,
                target,
                value,
            } => {
                if let Some(place) = self.place_path(target)? {
                    return Ok(TypedExpr {
                        span: expression.span,
                        ty,
                        kind: TypedExprKind::ProjectedAssign {
                            place,
                            operator: operator.clone(),
                            value: Box::new(self.expression(value)?),
                        },
                    });
                }
                if let ExprKind::Index { receiver, index } = &target.kind {
                    let ExprKind::Name(receiver_name) = &receiver.kind else {
                        return Err(TypedHirError::UnsupportedCheckedForm);
                    };
                    let Some(ResolvedValue::Local(binding)) =
                        self.names.references.get(&receiver_name.span).copied()
                    else {
                        return Err(TypedHirError::UnsupportedCheckedForm);
                    };
                    return Ok(TypedExpr {
                        span: expression.span,
                        ty,
                        kind: TypedExprKind::ArraySet {
                            binding,
                            operator: operator.clone(),
                            index: Box::new(self.expression(index)?),
                            value: Box::new(self.expression(value)?),
                        },
                    });
                }
                if let ExprKind::Member {
                    receiver,
                    name,
                    optional: false,
                    scoped: false,
                } = &target.kind
                {
                    let ExprKind::Name(receiver_name) = &receiver.kind else {
                        return Err(TypedHirError::UnsupportedCheckedForm);
                    };
                    let Some(ResolvedValue::Local(binding)) =
                        self.names.references.get(&receiver_name.span).copied()
                    else {
                        return Err(TypedHirError::UnsupportedCheckedForm);
                    };
                    let field_name = self
                        .source
                        .get(name.span.start..name.span.end)
                        .ok_or(TypedHirError::UnsupportedCheckedForm)?
                        .to_owned();
                    let owner_type = self
                        .body
                        .expression_types
                        .get(&receiver.span)
                        .copied()
                        .ok_or(TypedHirError::MissingExpressionType)?;
                    let field_index = self.struct_field_index(owner_type, &field_name)?;
                    return Ok(TypedExpr {
                        span: expression.span,
                        ty,
                        kind: TypedExprKind::StructSet {
                            binding,
                            operator: operator.clone(),
                            name: field_name,
                            field_index,
                            value: Box::new(self.expression(value)?),
                        },
                    });
                }
                let ExprKind::Name(name) = &target.kind else {
                    return Err(TypedHirError::UnsupportedCheckedForm);
                };
                match self.names.references.get(&name.span).copied() {
                    Some(ResolvedValue::Local(binding)) => TypedExprKind::Assign {
                        operator: operator.clone(),
                        binding,
                        value: Box::new(self.expression(value)?),
                    },
                    Some(ResolvedValue::Module(ModuleBinding::Declaration(declaration))) => {
                        TypedExprKind::GlobalAssign {
                            declaration,
                            operator: operator.clone(),
                            value: Box::new(self.expression(value)?),
                        }
                    }
                    _ => return Err(TypedHirError::UnsupportedCheckedForm),
                }
            }
            ExprKind::Call { callee, arguments } => {
                if let ExprKind::Member { receiver, name, optional: false, scoped: false } = &callee.kind
                    && let Some(TypeKind::Interface(interface)) = self.body.expression_types.get(&receiver.span)
                        .and_then(|ty| self.types.get(*ty).ok())
                {
                    TypedExprKind::InterfaceCall {
                        direct_method: None,
                        interface: Some(*interface),
                        implementation_target: None,
                        method: self.source.get(name.span.start..name.span.end).ok_or(TypedHirError::UnsupportedCheckedForm)?.to_owned(),
                        receiver: Box::new(self.expression(receiver)?),
                        arguments: self.call_arguments(expression.span, arguments)?,
                    }
                } else if let ExprKind::Member { receiver, name, optional: false, scoped: false } = &callee.kind
                    && let Some(TypeKind::Nominal { declaration, .. }) = self.body.expression_types.get(&receiver.span)
                        .and_then(|ty| self.types.get(*ty).ok())
                    && self.body.method_references.contains_key(&name.span)
                {
                    TypedExprKind::InterfaceCall {
                        direct_method: self.body.method_references.get(&name.span).copied(),
                        interface: None,
                        implementation_target: Some(*declaration),
                        method: self.source.get(name.span.start..name.span.end).ok_or(TypedHirError::UnsupportedCheckedForm)?.to_owned(),
                        receiver: Box::new(self.expression(receiver)?),
                        arguments: self.call_arguments(expression.span, arguments)?,
                    }
                } else if let ExprKind::Member {
                    receiver,
                    name,
                    optional: false,
                    scoped: false,
                } = &callee.kind
                    && self.source.get(name.span.start..name.span.end) == Some("append")
                    && let ExprKind::Name(receiver_name) = &receiver.kind
                    && let Some(ResolvedValue::Local(binding)) =
                        self.names.references.get(&receiver_name.span).copied()
                {
                    TypedExprKind::ArrayAppend {
                        binding,
                        value: Box::new(self.expression(&arguments[0])?),
                    }
                } else {
                    TypedExprKind::Call {
                        callee: Box::new(self.expression(callee)?),
                        arguments: self.call_arguments(expression.span, arguments)?,
                    }
                }
            }
            ExprKind::Lambda {
                asynchronous,
                parameters,
                body,
            } => {
                let (code, captures) =
                    self.closure(expression, *asynchronous, parameters, body, ty)?;
                TypedExprKind::MakeClosure { code, captures }
            }
            ExprKind::Member { receiver, name, .. } => {
                if let Some(resolved) = self.names.member_references.get(&name.span).copied() {
                    TypedExprKind::ResolvedValue(resolved)
                } else if self.source.get(name.span.start..name.span.end) == Some("length")
                    && self
                        .body
                        .expression_types
                        .get(&receiver.span)
                        .is_some_and(|ty| matches!(self.types.get(*ty), Ok(TypeKind::Array(_))))
                {
                    TypedExprKind::ArrayLength(Box::new(self.expression(receiver)?))
                } else {
                    TypedExprKind::StructField {
                        receiver: Box::new(self.expression(receiver)?),
                        name: self
                            .source
                            .get(name.span.start..name.span.end)
                            .ok_or(TypedHirError::UnsupportedCheckedForm)?
                            .to_owned(),
                        field_index: self.struct_field_index(
                            self.body
                                .expression_types
                                .get(&receiver.span)
                                .copied()
                                .ok_or(TypedHirError::MissingExpressionType)?,
                            self.source
                                .get(name.span.start..name.span.end)
                                .ok_or(TypedHirError::UnsupportedCheckedForm)?,
                        )?,
                    }
                }
            }
            ExprKind::Index { receiver, index } => TypedExprKind::Index {
                receiver: Box::new(self.expression(receiver)?),
                index: Box::new(self.expression(index)?),
            },
            ExprKind::Await(value) => TypedExprKind::Await(Box::new(self.expression(value)?)),
            ExprKind::Match { value, arms } => {
                let (value, declaration, arms) = self.match_arms(value, arms, Self::expression)?;
                TypedExprKind::Match { value: Box::new(value), declaration, arms }
            }
            ExprKind::Conditional {
                condition,
                then_value,
                else_value,
            } => TypedExprKind::Conditional {
                condition: Box::new(self.expression(condition)?),
                then_value: Box::new(self.expression(then_value)?),
                else_value: Box::new(self.expression(else_value)?),
            },
            ExprKind::StructInit { fields, .. } => {
                let TypeKind::Nominal { declaration, .. } = self
                    .types
                    .get(ty)
                    .map_err(|_| TypedHirError::UnsupportedCheckedForm)?
                else {
                    return Err(TypedHirError::UnsupportedCheckedForm);
                };
                let declaration = *declaration;
                let mut lowered_fields = fields
                    .iter()
                    .map(|(name, value)| {
                        let value = self.expression(value)?;
                        let name = self
                            .source
                            .get(name.span.start..name.span.end)
                            .ok_or(TypedHirError::UnsupportedCheckedForm)?
                            .to_owned();
                        let field_index = self.struct_field_index(ty, &name)?;
                        Ok((name, field_index, value))
                    })
                    .collect::<Result<Vec<_>, TypedHirError>>()?;
                let definition = self
                    .graph
                    .module(declaration.module)
                    .and_then(|module| module.syntax.items.get(declaration.item_index))
                    .and_then(|item| match &item.kind {
                        ItemKind::Struct(definition) => Some(definition),
                        _ => None,
                    })
                    .ok_or(TypedHirError::UnsupportedCheckedForm)?;
                for field in &definition.fields {
                    let name = self
                        .graph
                        .module(declaration.module)
                        .and_then(|module| {
                            module
                                .syntax
                                .source
                                .get(field.name.span.start..field.name.span.end)
                        })
                        .ok_or(TypedHirError::UnsupportedCheckedForm)?
                        .to_owned();
                    if lowered_fields
                        .iter()
                        .any(|(initialized, _, _)| initialized == &name)
                    {
                        continue;
                    }
                    if let Some(default) = &field.default {
                        let value = self.expression(default)?;
                        lowered_fields.push((
                            name.clone(),
                            self.struct_field_index(ty, &name)?,
                            value,
                        ));
                    }
                }
                TypedExprKind::MakeStruct {
                    declaration,
                    fields: lowered_fields,
                }
            }
            ExprKind::Cast { value, .. } => {
                let value = self.expression(value)?;
                if value.ty == ty {
                    TypedExprKind::Group(Box::new(value))
                } else if matches!(self.types.get(ty), Ok(TypeKind::Function { .. })) {
                    TypedExprKind::CallableNarrow(Box::new(value))
                } else {
                    TypedExprKind::CheckedCast(Box::new(value))
                }
            }
            ExprKind::Function(_) => {
                return Err(TypedHirError::UnsupportedCheckedForm);
            }
        };
        let mut lowered = TypedExpr { span, ty, kind };
        if let ExprKind::Name(name) = expression.kind
            && let Some(&storage) = self.body.narrowed_reads.get(&name.span)
        {
            let Ok(TypeKind::Optional(inner)) = self.types.get(storage) else {
                return Err(TypedHirError::UnsupportedCheckedForm);
            };
            lowered.ty = storage;
            lowered = TypedExpr {
                span,
                ty: *inner,
                kind: TypedExprKind::OptionalUnwrap(Box::new(lowered)),
            };
        }
        if lowered.ty != target_type {
            lowered = TypedExpr { span, ty: target_type, kind: TypedExprKind::OptionalWrap(Box::new(lowered)) };
        }
        Ok(lowered)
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
    use crate::types::TypeKind;
    use std::fs;
    use std::path::PathBuf;
    use std::sync::atomic::{AtomicU64, Ordering};

    static NEXT_TEMP_ID: AtomicU64 = AtomicU64::new(0);

    struct TempTree(PathBuf);

    impl TempTree {
        fn write(&self, relative: &str, source: &str) -> PathBuf {
            let path = self.0.join(relative);
            fs::write(&path, source).unwrap();
            path
        }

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
                .join(format!("vj-engine-typed-hir-{}-{id}", std::process::id()));
            fs::create_dir_all(&path).unwrap();
            Self(path)
        }
    }

    impl Drop for TempTree {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }

    #[test]
    fn lowers_mutable_array_append_and_length_to_explicit_runtime_nodes() {
        crate::isolate_test!(
            lowers_mutable_array_append_and_length_to_explicit_runtime_nodes,
            __isolated_body_lowers_mutable_array_append_and_length_to_explicit_runtime_nodes
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_lowers_mutable_array_append_and_length_to_explicit_runtime_nodes() {
        let tree = TempTree::new();
        let session = tree.checked(
            "func main() -> int { mut values = [1]; let snapshot = values; values.append(2); if values.length != 2 || snapshot.length != 1 { return 1; } return values[1] + snapshot[0]; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let typed = checked.lower_typed_hir().unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();

        assert!(!typed.modules[0].functions.is_empty());
        assert!(!cfg.modules[0].functions.is_empty());
    }

    #[test]
    fn lowers_checked_function_with_resolved_locals_and_async_task_types() {
        crate::isolate_test!(
            lowers_checked_function_with_resolved_locals_and_async_task_types,
            __isolated_body_lowers_checked_function_with_resolved_locals_and_async_task_types
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_lowers_checked_function_with_resolved_locals_and_async_task_types() {
        let tree = TempTree::new();
        let session = tree.checked(
            "func add(left: int, right: int) -> int { let sum: int = left + right; return sum; }\nasync func waitFor(task: Task<int>) -> int { let base: int = 2; let value: int = await task; return base + value; }\nfunc greet(name: string) -> string { return `hello ${name}`; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let typed = checked.lower_typed_hir().unwrap();

        assert_eq!(typed.modules.len(), 1);
        assert_eq!(typed.modules[0].functions.len(), 3);
        let add = &typed.modules[0].functions[0];
        assert!(!add.asynchronous);
        assert_eq!(add.parameters.len(), 2);
        let TypedStmtKind::Variable {
            initializer: Some(initializer),
            ..
        } = &add.body.statements[0].kind
        else {
            panic!("expected a typed local initializer");
        };
        let TypedExprKind::Binary { left, right, .. } = &initializer.kind else {
            panic!("expected a typed binary operation");
        };
        assert!(matches!(
            left.kind,
            TypedExprKind::ResolvedValue(ResolvedValue::Local(_))
        ));
        assert!(matches!(
            right.kind,
            TypedExprKind::ResolvedValue(ResolvedValue::Local(_))
        ));

        let asynchronous = &typed.modules[0].functions[1];
        assert!(asynchronous.asynchronous);
        let TypedStmtKind::Variable {
            initializer: Some(awaited),
            ..
        } = &asynchronous.body.statements[1].kind
        else {
            panic!("expected the await result local");
        };
        let TypedExprKind::Await(task) = &awaited.kind else {
            panic!("expected a typed await node");
        };
        assert!(matches!(
            typed.types().get(task.ty),
            Ok(TypeKind::Task(result)) if *result == awaited.ty
        ));

        let greet = &typed.modules[0].functions[2];
        let TypedStmtKind::Return(Some(greeting)) = &greet.body.statements[0].kind else {
            panic!("expected the template return value");
        };
        let TypedExprKind::Template(parts) = &greeting.kind else {
            panic!("expected the typed template expression");
        };
        let TypedTemplatePart::Text(text_span) = parts[0] else {
            panic!("expected source-backed template text");
        };
        assert_eq!(
            typed.source_text(greet.declaration.module, text_span),
            Some("hello ")
        );
    }

    #[test]
    fn lowers_closures_with_precise_capture_layouts_and_shared_mutability() {
        crate::isolate_test!(
            lowers_closures_with_precise_capture_layouts_and_shared_mutability,
            __isolated_body_lowers_closures_with_precise_capture_layouts_and_shared_mutability
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_lowers_closures_with_precise_capture_layouts_and_shared_mutability() {
        let tree = TempTree::new();
        let session = tree.checked(
            "func make(root: int) -> (int) -> int { var total: int = 0; return (delta: int) => { total = total + delta + root + root + root; return total; }; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let typed = checked.lower_typed_hir().unwrap();

        let function = &typed.modules[0].functions[0];
        let TypedStmtKind::Return(Some(closure_value)) = &function.body.statements[1].kind else {
            panic!("expected a returned closure value");
        };
        let TypedExprKind::MakeClosure { code, captures } = &closure_value.kind else {
            panic!("expected explicit closure construction in typed HIR");
        };
        assert_eq!(typed.modules[0].closures.len(), 1);
        let closure = &typed.modules[0].closures[0];
        assert_eq!(closure.code, *code);
        assert_eq!(closure.parameters.len(), 1);
        assert_eq!(closure.captures, *captures);
        assert_eq!(captures.len(), 2);
        assert_eq!(
            captures
                .iter()
                .map(|capture| capture.binding)
                .collect::<std::collections::HashSet<_>>()
                .len(),
            captures.len(),
            "one closure environment slot is created for each distinct captured binding"
        );
        assert_eq!(
            captures
                .iter()
                .filter(|capture| capture.mode == CaptureMode::SharedCell)
                .count(),
            1
        );
        assert_eq!(
            captures
                .iter()
                .filter(|capture| capture.mode == CaptureMode::Value)
                .count(),
            1
        );
        assert!(matches!(closure.body, TypedClosureBody::Block(_)));
        let cfg = checked.lower_typed_cfg().unwrap();
        assert_eq!(cfg.modules[0].closures.len(), 1);
        assert_eq!(cfg.modules[0].closures[0].closure_code, Some(*code));
    }

    #[test]
    fn lowers_array_for_in_to_typed_iteration_hir() {
        crate::isolate_test!(
            lowers_array_for_in_to_typed_iteration_hir,
            __isolated_body_lowers_array_for_in_to_typed_iteration_hir
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_lowers_array_for_in_to_typed_iteration_hir() {
        let tree = TempTree::new();
        let session = tree.checked(
            "func sum(values: [int]) -> int { let mut total: int = 0; for value in values { total = total + value; } return total; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let typed = checked.lower_typed_hir().unwrap();
        let TypedStmtKind::Variable {
            initializer: Some(_),
            ..
        } = &typed.modules[0].functions[0].body.statements[0].kind
        else {
            panic!("expected accumulator initialization");
        };
        let TypedStmtKind::ForEach {
            binding,
            element_type,
            iterable,
            ..
        } = &typed.modules[0].functions[0].body.statements[1].kind
        else {
            panic!("expected typed array iteration");
        };
        assert!(matches!(
            typed.types().get(iterable.ty),
            Ok(crate::types::TypeKind::Array(element)) if element == element_type
        ));
        assert_eq!(typed.modules[0].functions[0].body.statements.len(), 3);
        assert!(
            typed.modules[0].functions[0]
                .body
                .statements
                .iter()
                .any(|statement| matches!(
                    &statement.kind,
                    TypedStmtKind::ForEach { binding: actual, .. } if actual == binding
                ))
        );
    }

    #[test]
    fn lowers_module_initializers_and_constants_in_dependency_order() {
        crate::isolate_test!(
            lowers_module_initializers_and_constants_in_dependency_order,
            __isolated_body_lowers_module_initializers_and_constants_in_dependency_order
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_lowers_module_initializers_and_constants_in_dependency_order() {
        let tree = TempTree::new();
        let session = tree.checked(
            "const seed: int = 40;\nvar answer: int = seed + 2;\nfunc main() -> int { return answer; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let typed = checked.lower_typed_hir().unwrap();

        assert_eq!(typed.initialization_order, checked.initialization_order());
        let items = &typed.modules[0].initializers;
        assert_eq!(items.len(), 2);
        assert!(matches!(
            items[0],
            TypedModuleItem::Constant {
                value: crate::constant_analysis::ConstantValue::Int(40),
                ..
            }
        ));
        let TypedModuleItem::Variable { initializer, .. } = &items[1] else {
            panic!("expected a runtime module initializer");
        };
        let TypedExprKind::Binary { left, .. } = &initializer.kind else {
            panic!("expected the checked module initializer expression");
        };
        assert!(matches!(
            left.kind,
            TypedExprKind::ResolvedValue(ResolvedValue::Module(_))
        ));

        let cfg = checked.lower_typed_cfg().unwrap();
        let module = cfg
            .modules
            .iter()
            .find(|module| module.module == typed.modules[0].module)
            .unwrap();
        assert_eq!(module.constants.len(), 1);
        assert_eq!(module.globals.len(), 1);
        let initializer = module.initializer.as_ref().unwrap();
        assert!(
            initializer
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .any(|instruction| matches!(
                    instruction.kind,
                    crate::cfg_ir::CfgInstructionKind::StoreGlobal { .. }
                ))
        );
    }

    #[test]
    fn lowers_imported_calls_to_declaration_identity() {
        crate::isolate_test!(
            lowers_imported_calls_to_declaration_identity,
            __isolated_body_lowers_imported_calls_to_declaration_identity
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_lowers_imported_calls_to_declaration_identity() {
        let tree = TempTree::new();
        let dependency = tree.write("math.vj", "export func answer() -> int { return 42; }\n");
        let session = tree.checked(
            "import { answer } from \"./math.vj\";\nfunc main() -> int { return answer(); }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let typed = checked.lower_typed_hir().unwrap();
        let dependency = dependency.canonicalize().unwrap();
        let dependency_id = checked
            .graph()
            .modules()
            .iter()
            .find(|module| module.path == dependency)
            .unwrap()
            .id;

        assert_eq!(typed.initialization_order[0], dependency_id);
        let function = &typed.modules[0].functions[0];
        let TypedStmtKind::Return(Some(call)) = &function.body.statements[0].kind else {
            panic!("expected a returned call");
        };
        let TypedExprKind::Call { callee, .. } = &call.kind else {
            panic!("expected the typed call");
        };
        assert!(matches!(
            callee.kind,
            TypedExprKind::ResolvedValue(ResolvedValue::Module(
                crate::semantic::ModuleBinding::Declaration(declaration)
            )) if declaration.module == dependency_id
        ));

        let cfg = checked.lower_typed_cfg().unwrap();
        let entry_module = cfg
            .modules
            .iter()
            .find(|module| module.module.index() == 0)
            .unwrap();
        assert!(
            entry_module.functions[0]
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .any(|instruction| matches!(
                    instruction.kind,
                    crate::cfg_ir::CfgInstructionKind::Call { .. }
                ))
        );
    }

    #[test]
    fn lowers_async_short_circuit_and_conditional_control_flow_to_typed_cfg() {
        crate::isolate_test!(
            lowers_async_short_circuit_and_conditional_control_flow_to_typed_cfg,
            __isolated_body_lowers_async_short_circuit_and_conditional_control_flow_to_typed_cfg
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_lowers_async_short_circuit_and_conditional_control_flow_to_typed_cfg() {
        let tree = TempTree::new();
        let session = tree.checked(
            "async func select(task: Task<int>, enabled: bool) -> int { let keep: int = 4; let dead: int = 9; let value: int = await task; if (enabled && true) { return (enabled ? value : 0) + keep; } else { return keep; } }\nasync func addAfter(task: Task<int>, left: int) -> int { return left + await task; }\nasync func loopAcross(task: Task<int>, enabled: bool) -> int { var total: int = 0; while (enabled) { let value: int = await task; total = total + value; continue; } return total; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let function = &cfg.modules[0].functions[0];

        assert!(function.asynchronous);
        assert_eq!(function.entry, crate::cfg_ir::CfgBlockId(0));
        assert!(function.blocks.iter().all(|block| {
            block
                .terminator
                .successors()
                .all(|successor| successor.0 < function.blocks.len())
        }));
        assert!(function.blocks.iter().any(|block| matches!(
            block.terminator,
            crate::cfg_ir::CfgTerminator::Suspend { .. }
        )));
        assert!(function.blocks.iter().any(|block| matches!(
            block.terminator,
            crate::cfg_ir::CfgTerminator::Branch { .. }
        )));
        assert!(
            function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .any(|instruction| {
                    matches!(
                        instruction.kind,
                        crate::cfg_ir::CfgInstructionKind::ResumeValue
                    )
                })
        );
        assert!(function.blocks.iter().flat_map(|block| &block.instructions).any(|instruction| {
            matches!(&instruction.kind, crate::cfg_ir::CfgInstructionKind::Phi(inputs) if inputs.len() == 2)
        }));
        assert!(function.blocks.iter().all(|block| match &block.terminator {
            crate::cfg_ir::CfgTerminator::Suspend { task_type, result_type, .. } => {
                matches!(checked.module_analysis().types.get(*task_type), Ok(TypeKind::Task(result)) if result == result_type)
            }
            _ => true,
        }));

        let liveness = crate::cfg_liveness::analyze_cfg_async_liveness(&cfg).unwrap();
        assert_eq!(liveness.len(), 3);
        assert_eq!(liveness[0].suspensions.len(), 1);
        assert!(
            liveness[0]
                .local_slots
                .iter()
                .any(|slot| slot.binding == function.parameters[1].binding)
        );
        let source = &checked.graph().modules()[0].syntax.source;
        let names = &checked.module_analysis().value_names[0].locals;
        let binding_named = |name: &str| {
            let start = source.find(name).unwrap();
            names
                .iter()
                .find(|(span, _)| span.start == start)
                .unwrap()
                .1
        };
        let keep = binding_named("keep");
        let dead = binding_named("dead");
        assert!(
            liveness[0]
                .local_slots
                .iter()
                .any(|slot| slot.binding == *keep)
        );
        assert!(
            !liveness[0]
                .local_slots
                .iter()
                .any(|slot| slot.binding == *dead)
        );
        assert_eq!(liveness[1].suspensions.len(), 1);
        assert_eq!(liveness[1].suspensions[0].live_values.len(), 1);
        assert_eq!(liveness[1].value_slots.len(), 1);
        assert_eq!(liveness[2].suspensions.len(), 1);
        assert!(liveness[2].suspensions[0].live_locals.len() >= 2);
    }

    #[test]
    fn async_liveness_keeps_locals_used_only_by_a_later_closure_capture() {
        crate::isolate_test!(
            async_liveness_keeps_locals_used_only_by_a_later_closure_capture,
            __isolated_body_async_liveness_keeps_locals_used_only_by_a_later_closure_capture
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_async_liveness_keeps_locals_used_only_by_a_later_closure_capture() {
        let tree = TempTree::new();
        let session = tree.checked(
            "async func applyAfter(task: Task<int>, saved: int) -> int { let result = await task; let apply: func(int) -> int = (value: int) => value + saved; return apply(result); }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let function = &cfg.modules[0].functions[0];
        let saved = function.parameters[1].binding;

        let liveness = crate::cfg_liveness::analyze_cfg_async_liveness(&cfg).unwrap();

        assert_eq!(liveness.len(), 1);
        assert_eq!(liveness[0].suspensions.len(), 1);
        assert!(
            liveness[0].suspensions[0].live_locals.contains(&saved),
            "a local captured by a closure after resume must remain in the async frame"
        );
    }

    #[test]
    fn synchronous_liveness_publishes_live_locals_and_values_at_call_safepoints() {
        crate::isolate_test!(synchronous_liveness_publishes_live_locals_and_values_at_call_safepoints, __isolated_body_synchronous_liveness_publishes_live_locals_and_values_at_call_safepoints);
    }

    #[allow(dead_code)]
    fn __isolated_body_synchronous_liveness_publishes_live_locals_and_values_at_call_safepoints() {
        let tree = TempTree::new();
        let session = tree.checked(
            "func identity(value: int) -> int { return value; } func entry() -> int { let keep = 40; let answer = identity(2); return keep + answer; }\n",
        );
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let entry = &cfg.modules[0].functions[1];
        let call = entry
            .blocks
            .iter()
            .flat_map(|block| {
                block
                    .instructions
                    .iter()
                    .enumerate()
                    .map(move |(index, instruction)| (block.id, index, instruction))
            })
            .find(|(_, _, instruction)| {
                matches!(
                    instruction.kind,
                    crate::cfg_ir::CfgInstructionKind::Call { .. }
                )
            })
            .unwrap();

        let liveness = crate::cfg_liveness::analyze_cfg_function_liveness(&cfg).unwrap();
        let function_liveness = liveness
            .iter()
            .find(|facts| {
                facts.function
                    == crate::cfg_liveness::CfgFunctionIdentity::Declaration(
                        entry.declaration.unwrap(),
                    )
            })
            .unwrap();
        let safepoint = function_liveness
            .safepoints
            .iter()
            .find(|point| point.block == call.0 && point.instruction_index == call.1)
            .unwrap();

        assert!(!safepoint.live_slots.is_empty());
        assert!(safepoint.live_values.len() >= 2);
        assert!(
            !safepoint
                .live_values
                .iter()
                .any(|value| Some(value.id) == call.2.result.map(|result| result.id)),
            "the call result is defined after its safepoint and must not be rooted before it"
        );
        assert!(
            crate::cfg_liveness::analyze_cfg_async_liveness(&cfg)
                .unwrap()
                .is_empty(),
            "sync-only functions remain absent from the suspension-only API"
        );
    }
}
