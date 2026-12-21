//! Resolved signatures for named functions in a complete source module graph.
//!
//! Function parameters require declared types. An omitted result annotation is
//! the language's `void` result. Signatures refer to interned session-local
//! types and are keyed by declaration identity, so imports and forward calls do
//! not depend on source order or repeated name lookup.

use crate::module_graph::{HostFunctionId, ImportTarget, ModuleGraph, ModuleId};
use crate::semantic::{
    DeclarationId, MethodDeclarationId, ModuleSymbols, PreludeBindingId, PreludeSymbols, SemanticDiagnostic,
    SemanticDiagnosticCode,
};
use crate::syntax::{ItemKind, Type};
use crate::type_definitions::{TypeDefinitionError, TypeDefinitionTable};
use crate::type_resolver::ModuleTypeResolution;
use crate::types::{
    BuiltinType, ExternalEnumVariantLayout, ExternalNominalLayout, ExternalStructFieldLayout,
    ExternalType, TypeId, TypeKind, TypeStore, TypeStoreError,
};
use crate::syntax::Span;
use std::collections::HashMap;
use std::path::PathBuf;

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct ParameterSignature {
    pub ty: TypeId,
    pub variadic: bool,
    pub has_default: bool,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct FunctionSignature {
    pub declaration: DeclarationId,
    pub asynchronous: bool,
    pub parameters: Vec<ParameterSignature>,
    pub result: TypeId,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct MethodSignature {
    pub declaration: MethodDeclarationId,
    pub asynchronous: bool,
    pub parameters: Vec<ParameterSignature>,
    pub result: TypeId,
}

#[derive(Clone, Debug, Default, Eq, PartialEq)]
pub struct FunctionSignatures {
    functions: HashMap<DeclarationId, FunctionSignature>,
    methods: HashMap<MethodDeclarationId, MethodSignature>,
    interfaces: HashMap<(DeclarationId, String), (Vec<ParameterSignature>, TypeId)>,
}

pub fn lower_prelude_functions(
    prelude: &PreludeSymbols,
    types: &mut TypeStore,
) -> Result<HashMap<PreludeBindingId, TypeId>, TypeStoreError> {
    prelude
        .functions()
        .map(|(binding, signature)| {
            let function = lower_external_signature(signature, types)?;
            Ok((binding, function))
        })
        .collect()
}

pub fn lower_host_functions(
    graph: &ModuleGraph,
    module_symbols: &[ModuleSymbols],
    type_names: &[ModuleTypeResolution<'_>],
    types: &mut TypeStore,
) -> Result<HashMap<HostFunctionId, TypeId>, String> {
    if module_symbols.len() != graph.modules().len() {
        return Err("host ABI type resolution received mismatched module symbols".to_owned());
    }
    let definitions = TypeDefinitionTable::new(graph, type_names)
        .map_err(|error| format!("invalid host ABI type definitions: {error:?}"))?;
    for module in graph.host_modules() {
        for nominal in &module.spec.nominal_types {
            lower_host_external_type(
                &ExternalType::Nominal(nominal.clone()),
                graph,
                module_symbols,
                &definitions,
                types,
            )?;
        }
    }
    graph
        .host_modules()
        .iter()
        .flat_map(|module| {
            module
                .spec
                .functions
                .iter()
                .enumerate()
                .map(move |(ordinal, function)| {
                    (HostFunctionId::new(module.id, ordinal), &function.signature)
                })
        })
        .map(|(binding, signature)| {
            let parameters = signature
                .parameters
                .iter()
                .map(|ty| lower_host_external_type(ty, graph, module_symbols, &definitions, types))
                .collect::<Result<Vec<_>, _>>()?;
            let result = lower_host_external_type(
                &signature.result,
                graph,
                module_symbols,
                &definitions,
                types,
            )?;
            let function = types
                .intern(TypeKind::Function { parameters, result })
                .map_err(|error| format!("could not intern host function type: {error:?}"))?;
            Ok((binding, function))
        })
        .collect()
}

fn lower_host_external_type(
    ty: &ExternalType,
    graph: &ModuleGraph,
    module_symbols: &[ModuleSymbols],
    definitions: &TypeDefinitionTable<'_>,
    types: &mut TypeStore,
) -> Result<TypeId, String> {
    if let ExternalType::Nominal(key) = ty {
        let declaration = graph
            .modules()
            .iter()
            .flat_map(|module| &module.imports)
            .find_map(|import| {
                if import.specifier != key.module {
                    return None;
                }
                let ImportTarget::Source(target) = import.target else {
                    return None;
                };
                module_symbols
                    .get(target.index())?
                    .exported_declaration(&key.name)
            })
            .ok_or_else(|| {
                format!(
                    "host ABI nominal type '{}.{}' is not an imported exported type",
                    key.module, key.name
                )
            })?;
        let module = graph
            .module(declaration.module)
            .ok_or_else(|| "host ABI nominal type refers to a missing module".to_owned())?;
        let item = module
            .syntax
            .items
            .get(declaration.item_index)
            .ok_or_else(|| "host ABI nominal type refers to a missing declaration".to_owned())?;
        if !matches!(item.kind, ItemKind::Struct(_) | ItemKind::Enum(_)) {
            return Err(format!(
                "host ABI nominal type '{}.{}' must name a struct or enum",
                key.module, key.name
            ));
        }
        let id = types
            .intern(TypeKind::Nominal {
                declaration,
                arguments: Vec::new(),
            })
            .map_err(|error| format!("could not intern host ABI type: {error:?}"))?;
        let layout = nominal_layout(graph, definitions, declaration, id, types)?;
        types
            .bind_external_nominal(key.clone(), id, layout)
            .map_err(|error| format!("could not bind host ABI nominal type: {error:?}"))?;
        return Ok(id);
    }
    let kind = match ty {
        ExternalType::Builtin(builtin) => TypeKind::Builtin(*builtin),
        ExternalType::Nominal(_) => unreachable!("nominal type handled above"),
        ExternalType::Array(element) => TypeKind::Array(lower_host_external_type(
            element,
            graph,
            module_symbols,
            definitions,
            types,
        )?),
        ExternalType::Optional(inner) => TypeKind::Optional(lower_host_external_type(
            inner,
            graph,
            module_symbols,
            definitions,
            types,
        )?),
        ExternalType::Task(result) => TypeKind::Task(lower_host_external_type(
            result,
            graph,
            module_symbols,
            definitions,
            types,
        )?),
        ExternalType::Function(parameters, result) => TypeKind::Function {
            parameters: parameters
                .iter()
                .map(|parameter| {
                    lower_host_external_type(parameter, graph, module_symbols, definitions, types)
                })
                .collect::<Result<Vec<_>, _>>()?,
            result: lower_host_external_type(result, graph, module_symbols, definitions, types)?,
        },
    };
    types
        .intern(kind)
        .map_err(|error| format!("could not intern host ABI type: {error:?}"))
}

fn nominal_layout(
    graph: &ModuleGraph,
    definitions: &TypeDefinitionTable<'_>,
    declaration: DeclarationId,
    nominal: TypeId,
    types: &mut TypeStore,
) -> Result<ExternalNominalLayout, String> {
    let module = graph
        .module(declaration.module)
        .ok_or_else(|| "host ABI nominal layout refers to a missing module".to_owned())?;
    let item = module
        .syntax
        .items
        .get(declaration.item_index)
        .ok_or_else(|| "host ABI nominal layout refers to a missing declaration".to_owned())?;
    match &item.kind {
        ItemKind::Enum(definition) => definition
            .variants
            .iter()
            .enumerate()
            .map(|(index, variant)| {
                let payload = definitions
                    .enum_variant_payloads(nominal, index, types)
                    .map_err(|error| format!("could not lower host enum layout: {error:?}"))?
                    .into_iter()
                    .map(|(ty, _)| ty)
                    .collect();
                Ok(ExternalEnumVariantLayout {
                    name: module.syntax.name_text(variant.name).to_owned(),
                    payload,
                })
            })
            .collect::<Result<Vec<_>, String>>()
            .map(ExternalNominalLayout::Enum),
        ItemKind::Struct(definition) => {
            let field_types = definitions.nominal_fields(nominal, types).map_err(
                |error: TypeDefinitionError| {
                    format!("could not lower host struct layout: {error:?}")
                },
            )?;
            if field_types.len() != definition.fields.len() {
                return Err("host struct field layout does not match its declaration".to_owned());
            }
            Ok(ExternalNominalLayout::Struct(
                definition
                    .fields
                    .iter()
                    .zip(field_types)
                    .map(|(field, (ty, _))| ExternalStructFieldLayout {
                        name: module.syntax.name_text(field.name).to_owned(),
                        ty,
                    })
                    .collect(),
            ))
        }
        _ => Err("host ABI nominal declaration is neither a struct nor an enum".to_owned()),
    }
}

pub(crate) fn lower_external_signature(
    signature: &crate::types::ExternalFunctionSignature,
    types: &mut TypeStore,
) -> Result<TypeId, TypeStoreError> {
    let parameters = signature
        .parameters
        .iter()
        .map(|parameter| lower_external_type(parameter, types))
        .collect::<Result<Vec<_>, _>>()?;
    let result = lower_external_type(&signature.result, types)?;
    types.intern(TypeKind::Function { parameters, result })
}

fn lower_external_type(ty: &ExternalType, types: &mut TypeStore) -> Result<TypeId, TypeStoreError> {
    let kind = match ty {
        ExternalType::Builtin(builtin) => TypeKind::Builtin(*builtin),
        ExternalType::Nominal(_) => {
            return Err(TypeStoreError::ExternalNominalRequiresGraphResolution);
        }
        ExternalType::Array(element) => TypeKind::Array(lower_external_type(element, types)?),
        ExternalType::Optional(inner) => TypeKind::Optional(lower_external_type(inner, types)?),
        ExternalType::Task(result) => TypeKind::Task(lower_external_type(result, types)?),
        ExternalType::Function(parameters, result) => TypeKind::Function {
            parameters: parameters
                .iter()
                .map(|parameter| lower_external_type(parameter, types))
                .collect::<Result<Vec<_>, _>>()?,
            result: lower_external_type(result, types)?,
        },
    };
    types.intern(kind)
}

impl FunctionSignatures {
    pub fn get(&self, declaration: DeclarationId) -> Option<&FunctionSignature> {
        self.functions.get(&declaration)
    }

    pub fn get_method(&self, declaration: MethodDeclarationId) -> Option<&MethodSignature> {
        self.methods.get(&declaration)
    }

    pub fn interface_method(&self, interface: DeclarationId, name: &str) -> Option<&(Vec<ParameterSignature>, TypeId)> {
        self.interfaces.get(&(interface, name.to_owned()))
    }

    pub fn len(&self) -> usize {
        self.functions.len()
    }

    pub fn is_empty(&self) -> bool {
        self.functions.is_empty()
    }
}

/// Resolve every named-function signature in the reachable module graph.
///
/// All inputs are outputs of preceding whole-graph phases. A malformed or
/// mismatched compiler-owned table is an internal semantic error, never an
/// implicit unknown type.
pub fn resolve_function_signatures(
    graph: &ModuleGraph,
    module_symbols: &[ModuleSymbols],
    lowered_type_roots: &[HashMap<crate::syntax::Span, TypeId>],
    types: &mut TypeStore,
) -> Result<FunctionSignatures, Vec<SemanticDiagnostic>> {
    if module_symbols.len() != graph.modules().len()
        || lowered_type_roots.len() != graph.modules().len()
        || graph.modules().iter().any(|module| {
            module_symbols
                .get(module.id.index())
                .is_none_or(|symbols| symbols.module != module.id)
        })
    {
        return Err(vec![diagnostic(
            graph,
            graph.modules().first().map(|module| module.id),
            0,
            SemanticDiagnosticCode::InvalidSemanticInput,
            "module tables do not match the source graph",
        )]);
    }

    let void = types
        .intern(TypeKind::Builtin(BuiltinType::Void))
        .map_err(|error| {
            vec![diagnostic(
                graph,
                graph.modules().first().map(|module| module.id),
                0,
                SemanticDiagnosticCode::ResourceLimit,
                format!("could not intern the void type: {error:?}"),
            )]
        })?;

    let mut functions = HashMap::new();
    let mut methods = HashMap::new();
    let mut interfaces = HashMap::new();
    let mut diagnostics = Vec::new();
    for module in graph.modules() {
        let Some(symbols) = module_symbols.get(module.id.index()) else {
            continue;
        };
        let Some(type_roots) = lowered_type_roots.get(module.id.index()) else {
            continue;
        };

        for (item_index, item) in module.syntax.items.iter().enumerate() {
            if let ItemKind::Interface(interface) = &item.kind {
                let declaration = DeclarationId { module: module.id, item_index };
                for method in &interface.methods {
                    let mut parameters = Vec::new();
                    let mut valid = true;
                    for parameter in &method.parameters {
                        let Some(annotation) = &parameter.ty else {
                            diagnostics.push(diagnostic(graph, Some(module.id), parameter.name.span.start, SemanticDiagnosticCode::MissingParameterType, "interface method parameters must declare a type"));
                            valid = false;
                            continue;
                        };
                        if let Some(ty) = type_roots.get(&annotation.span).copied() {
                            parameters.push(ParameterSignature { ty, variadic: parameter.variadic, has_default: parameter.default.is_some() });
                        } else {
                            diagnostics.push(diagnostic(graph, Some(module.id), annotation.span.start, SemanticDiagnosticCode::InvalidSemanticInput, "interface parameter type is missing its lowered type identity"));
                            valid = false;
                        }
                    }
                    let result = method.return_type.as_ref().and_then(|ty| type_roots.get(&ty.span).copied()).unwrap_or(void);
                    if valid {
                        interfaces.insert((declaration, module.syntax.name_text(method.name).to_owned()), (parameters, result));
                    }
                }
            }
            let mut declarations = Vec::new();
            match &item.kind {
                ItemKind::Function(function) => declarations.push((
                    function,
                    DeclarationId { module: module.id, item_index },
                    None,
                )),
                ItemKind::Impl(implementation) => {
                    for (method_index, function) in implementation.methods.iter().enumerate() {
                        declarations.push((function, DeclarationId { module: module.id, item_index }, Some(MethodDeclarationId {
                            module: module.id,
                            impl_item_index: item_index,
                            method_index,
                        })));
                    }
                }
                _ => continue,
            }
            for (function, declaration, method) in declarations {
            let mut parameters = Vec::with_capacity(function.parameters.len());
            let mut signature_valid = true;

            for (index, parameter) in function.parameters.iter().enumerate() {
                let Some(annotation) = &parameter.ty else {
                    diagnostics.push(diagnostic(
                        graph,
                        Some(module.id),
                        parameter.name.span.start,
                        SemanticDiagnosticCode::MissingParameterType,
                        "named function parameters must declare a type",
                    ));
                    signature_valid = false;
                    continue;
                };
                let Some(ty) = type_roots.get(&annotation.span).copied() else {
                    diagnostics.push(diagnostic(
                        graph,
                        Some(module.id),
                        annotation.span.start,
                        SemanticDiagnosticCode::InvalidSemanticInput,
                        "resolved parameter type is missing its lowered type identity",
                    ));
                    signature_valid = false;
                    continue;
                };
                if parameter.variadic && index + 1 != function.parameters.len() {
                    diagnostics.push(diagnostic(
                        graph,
                        Some(module.id),
                        parameter.name.span.start,
                        SemanticDiagnosticCode::InvalidFunctionSignature,
                        "a variadic parameter must be last",
                    ));
                    signature_valid = false;
                }
                parameters.push(ParameterSignature {
                    ty,
                    variadic: parameter.variadic,
                    has_default: parameter.default.is_some(),
                });
            }

            let result = function
                .return_type
                .as_ref()
                .and_then(|annotation| type_roots.get(&annotation.span).copied())
                .unwrap_or(void);
            if function
                .return_type
                .as_ref()
                .is_some_and(|annotation| !type_roots.contains_key(&annotation.span))
            {
                diagnostics.push(diagnostic(
                    graph,
                    Some(module.id),
                    function
                        .return_type
                        .as_ref()
                        .map_or(function.name.span.start, |ty| ty.span.start),
                    SemanticDiagnosticCode::InvalidSemanticInput,
                    "resolved function result type is missing its lowered type identity",
                ));
                signature_valid = false;
            }

            if signature_valid {
                let signature = FunctionSignature {
                    declaration,
                    asynchronous: function.asynchronous,
                    parameters,
                    result,
                };
                let inconsistent = if let Some(method) = method {
                    let method_signature = MethodSignature {
                        declaration: method,
                        asynchronous: signature.asynchronous,
                        parameters: signature.parameters,
                        result: signature.result,
                    };
                    methods.insert(method, method_signature).is_some()
                } else {
                    functions.insert(declaration, signature).is_some()
                        || !symbols.contains_declaration(module.syntax.name_text(function.name), declaration)
                };
                if inconsistent {
                    diagnostics.push(diagnostic(
                        graph,
                        Some(module.id),
                        function.name.span.start,
                        SemanticDiagnosticCode::InvalidSemanticInput,
                        "function declaration identity is inconsistent with its module table",
                    ));
                }
            }
            }
        }
    }

    if diagnostics.is_empty() {
        Ok(FunctionSignatures { functions, methods, interfaces })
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
