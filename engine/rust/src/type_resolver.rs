//! Graph-wide resolution of every source-level type name.
//!
//! This phase establishes type-name identities, generic arity, and complete
//! alias dependencies. Later phases lower type syntax and validate declarations.

use crate::module_graph::{ModuleGraph, ModuleId};
use crate::semantic::{
    DeclarationId, ModuleBinding, ModuleSymbols, SemanticDiagnostic, SemanticDiagnosticCode,
};
use crate::syntax::{
    Block, Expr, ExprKind, Function, FunctionExpr, ItemKind, LambdaBody, Module as SyntaxModule,
    Name, Parameter, Span, Stmt, StmtKind, TemplatePart, Type, TypeKind, TypePath, Variable,
};
use crate::types::{BuiltinType, TypeVariableId};
use std::collections::HashMap;
use std::collections::HashSet;
use std::path::{Path, PathBuf};

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum ResolvedTypeName {
    Builtin(BuiltinType),
    TaskConstructor,
    Variable(TypeVariableId),
    Declaration(DeclarationId),
}

#[derive(Clone, Debug, PartialEq)]
pub struct ModuleTypeResolution<'a> {
    pub module: ModuleId,
    /// Resolved semantic names keyed by the complete source type span.
    pub references: HashMap<Span, ResolvedTypeName>,
    /// Top-level type syntax roots in this module, borrowing the graph AST.
    pub type_roots: Vec<&'a Type>,
}

/// Resolve type names in all declarations and bodies in the static module graph.
///
/// Generic parameters are lexical type names scoped to their declaration.
/// Builtins occupy the type namespace independently of value and namespace
/// imports. Qualified type paths must name an imported namespace followed by
/// one exported type declaration.
pub fn resolve_type_names<'graph>(
    graph: &'graph ModuleGraph,
    module_symbols: &[ModuleSymbols],
) -> Result<Vec<ModuleTypeResolution<'graph>>, Vec<SemanticDiagnostic>> {
    if module_symbols.len() != graph.modules().len()
        || graph.modules().iter().any(|module| {
            module_symbols
                .get(module.id.index())
                .is_none_or(|symbols| symbols.module != module.id)
        })
    {
        return Err(vec![SemanticDiagnostic {
            path: graph
                .modules()
                .first()
                .map_or_else(PathBuf::new, |module| module.path.clone()),
            byte_offset: 0,
            code: SemanticDiagnosticCode::InvalidSemanticInput,
            message: "module symbol tables do not match the parsed module graph".to_owned(),
        }]);
    }

    let mut resolutions = Vec::with_capacity(graph.modules().len());
    let mut diagnostics = Vec::new();
    for module in graph.modules() {
        let mut resolver = TypeNameResolver {
            graph,
            syntax: &module.syntax,
            path: &module.path,
            module_symbols: &module_symbols[module.id.index()],
            all_module_symbols: module_symbols,
            diagnostics: &mut diagnostics,
            type_parameters: Vec::new(),
            references: HashMap::new(),
            type_roots: Vec::new(),
            type_depth: 0,
        };
        for (item_index, item) in module.syntax.items.iter().enumerate() {
            let owner = DeclarationId {
                module: module.id,
                item_index,
            };
            resolver.item(&item.kind, owner);
        }
        resolutions.push(ModuleTypeResolution {
            module: module.id,
            references: resolver.references,
            type_roots: resolver.type_roots,
        });
    }

    diagnostics.extend(alias_cycle_diagnostics(graph, &resolutions));
    if diagnostics.is_empty() {
        Ok(resolutions)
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

struct TypeNameResolver<'graph, 'symbols, 'diagnostics> {
    graph: &'graph ModuleGraph,
    syntax: &'graph SyntaxModule,
    path: &'graph Path,
    module_symbols: &'symbols ModuleSymbols,
    all_module_symbols: &'symbols [ModuleSymbols],
    diagnostics: &'diagnostics mut Vec<SemanticDiagnostic>,
    type_parameters: Vec<HashMap<String, TypeVariableId>>,
    references: HashMap<Span, ResolvedTypeName>,
    type_roots: Vec<&'graph Type>,
    type_depth: usize,
}

impl<'graph, 'symbols, 'diagnostics> TypeNameResolver<'graph, 'symbols, 'diagnostics> {
    fn item(&mut self, item: &'graph ItemKind, owner: DeclarationId) {
        match item {
            ItemKind::Function(function) => {
                self.push_type_parameters(owner, &function.type_parameters);
                self.function_contents(function);
                self.pop_type_parameters();
            }
            ItemKind::Impl(declaration) => {
                self.push_type_parameters(owner, &declaration.type_parameters);
                if let Some(interface_type) = &declaration.interface_type {
                    self.ty(interface_type);
                }
                self.ty(&declaration.target_type);
                for method in &declaration.methods {
                    self.push_type_parameters(owner, &method.type_parameters);
                    self.function_contents(method);
                    self.pop_type_parameters();
                }
                self.pop_type_parameters();
            }
            ItemKind::Variable(variable) => self.variable(variable),
            ItemKind::Struct(declaration) => {
                self.push_type_parameters(owner, &declaration.type_parameters);
                let mut field_names = HashSet::new();
                for field in &declaration.fields {
                    let spelling = self.syntax.name_text(field.name).to_owned();
                    if !field_names.insert(spelling.clone()) {
                        self.report(
                            field.name.span.start,
                            SemanticDiagnosticCode::DuplicateStructField,
                            format!("struct field '{spelling}' is declared more than once"),
                        );
                    }
                    self.parameter(field);
                }
                self.pop_type_parameters();
            }
            ItemKind::Enum(declaration) => {
                self.push_type_parameters(owner, &declaration.type_parameters);
                for variant in &declaration.variants {
                    for ty in &variant.payload {
                        self.ty(ty);
                    }
                }
                self.pop_type_parameters();
            }
            ItemKind::TypeAlias(alias) => {
                self.push_type_parameters(owner, &alias.type_parameters);
                self.ty(&alias.ty);
                self.pop_type_parameters();
            }
            ItemKind::Interface(interface) => {
                for method in &interface.methods {
                    for parameter in &method.parameters {
                        self.parameter(parameter);
                    }
                    if let Some(result) = &method.return_type {
                        self.ty(result);
                    }
                }
            }
            ItemKind::TopLevel(statement) => self.statement(statement),
            ItemKind::Import(_) => {}
        }
    }

    fn push_type_parameters(&mut self, owner: DeclarationId, names: &[Name]) {
        let mut parameters = HashMap::with_capacity(names.len());
        for (ordinal, name) in names.iter().enumerate() {
            let spelling = self.syntax.name_text(*name).to_owned();
            if parameters.contains_key(&spelling) {
                self.report(
                    name.span.start,
                    SemanticDiagnosticCode::DuplicateTypeParameter,
                    format!("duplicate type parameter '{spelling}'"),
                );
                continue;
            }
            let Ok(ordinal) = u32::try_from(ordinal) else {
                self.report(
                    name.span.start,
                    SemanticDiagnosticCode::ResourceLimit,
                    "declaration exceeds the supported type parameter count".to_owned(),
                );
                continue;
            };
            parameters.insert(spelling, TypeVariableId::new(owner, ordinal));
        }
        self.type_parameters.push(parameters);
    }

    fn pop_type_parameters(&mut self) {
        if self.type_parameters.pop().is_none() {
            self.report(
                0,
                SemanticDiagnosticCode::InvalidSemanticInput,
                "type parameter scope stack underflow".to_owned(),
            );
        }
    }

    fn function_contents(&mut self, function: &'graph Function) {
        for parameter in &function.parameters {
            self.parameter(parameter);
        }
        if let Some(return_type) = &function.return_type {
            self.ty(return_type);
        }
        self.block(&function.body);
    }

    fn function_expression(&mut self, function: &'graph FunctionExpr) {
        for parameter in &function.parameters {
            self.parameter(parameter);
        }
        if let Some(return_type) = &function.return_type {
            self.ty(return_type);
        }
        self.block(&function.body);
    }

    fn parameter(&mut self, parameter: &'graph Parameter) {
        if let Some(ty) = &parameter.ty {
            self.ty(ty);
        }
        if let Some(default) = &parameter.default {
            self.expression(default);
        }
    }

    fn variable(&mut self, variable: &'graph Variable) {
        if let Some(ty) = &variable.ty {
            self.ty(ty);
        }
        if let Some(initializer) = &variable.initializer {
            self.expression(initializer);
        }
    }

    fn ty(&mut self, ty: &'graph Type) {
        if self.type_depth == 0 {
            self.type_roots.push(ty);
        }
        self.type_depth += 1;
        match &ty.kind {
            TypeKind::Name(path) => {
                self.resolve_path(path, ty.span, 0);
            }
            TypeKind::Apply {
                constructor,
                arguments,
            } => {
                for argument in arguments {
                    self.ty(argument);
                }
                self.resolve_path(constructor, ty.span, arguments.len());
            }
            TypeKind::Array(element) | TypeKind::Pointer(element) | TypeKind::Optional(element) => {
                self.ty(element)
            }
            TypeKind::Union(members) => {
                for member in members {
                    self.ty(member);
                }
            }
            TypeKind::Function { parameters, result } => {
                for parameter in parameters {
                    self.ty(parameter);
                }
                self.ty(result);
            }
        }
        self.type_depth -= 1;
    }

    fn resolve_path(&mut self, path: &TypePath, span: Span, argument_count: usize) {
        let resolved = match path {
            TypePath::Single(name) => self.resolve_single(*name),
            TypePath::Qualified(parts) if parts.len() == 2 => {
                self.resolve_qualified(parts[0], parts[1])
            }
            TypePath::Qualified(parts) => {
                let text = parts
                    .iter()
                    .map(|part| self.syntax.name_text(*part))
                    .collect::<Vec<_>>()
                    .join(".");
                self.report(
                    parts.first().map_or(span.start, |name| name.span.start),
                    SemanticDiagnosticCode::InvalidQualifiedTypePath,
                    format!("qualified type path '{text}' must contain a module and a type name"),
                );
                None
            }
        };
        let Some((resolved, expected_arguments)) = resolved else {
            return;
        };
        if argument_count != expected_arguments {
            let name = match path {
                TypePath::Single(name) => self.syntax.name_text(*name).to_owned(),
                TypePath::Qualified(parts) => parts
                    .iter()
                    .map(|part| self.syntax.name_text(*part))
                    .collect::<Vec<_>>()
                    .join("."),
            };
            self.report(
                span.start,
                SemanticDiagnosticCode::TypeArgumentCount,
                format!(
                    "type '{name}' expects {expected_arguments} type argument(s), got {argument_count}"
                ),
            );
            return;
        }
        self.references.insert(span, resolved);
    }

    fn resolve_single(&mut self, name: Name) -> Option<(ResolvedTypeName, usize)> {
        let spelling = self.syntax.name_text(name).to_owned();
        if let Some(parameter) = self
            .type_parameters
            .iter()
            .rev()
            .find_map(|scope| scope.get(&spelling))
        {
            return Some((ResolvedTypeName::Variable(*parameter), 0));
        }
        if let Some(builtin) = builtin_type(&spelling) {
            return Some((ResolvedTypeName::Builtin(builtin), 0));
        }
        if let Some(binding) = self.module_symbols.binding(&spelling) {
            return self.resolve_declaration_binding(binding, name.span.start, &spelling);
        }
        if spelling == "Task" {
            return Some((ResolvedTypeName::TaskConstructor, 1));
        }
        self.report(
            name.span.start,
            SemanticDiagnosticCode::UnresolvedTypeName,
            format!("unresolved type name '{spelling}'"),
        );
        None
    }

    fn resolve_qualified(
        &mut self,
        namespace: Name,
        member: Name,
    ) -> Option<(ResolvedTypeName, usize)> {
        let namespace_name = self.syntax.name_text(namespace);
        let member_name = self.syntax.name_text(member);
        let Some(ModuleBinding::Namespace(target_module)) =
            self.module_symbols.binding(namespace_name)
        else {
            self.report(
                namespace.span.start,
                SemanticDiagnosticCode::InvalidQualifiedTypePath,
                format!("'{namespace_name}' is not an imported module namespace"),
            );
            return None;
        };
        let Some(target_symbols) = self.all_module_symbols.get(target_module.index()) else {
            self.report(
                member.span.start,
                SemanticDiagnosticCode::InvalidSemanticInput,
                "namespace import refers to a module without a symbol table".to_owned(),
            );
            return None;
        };
        let Some(declaration) = target_symbols.exported_declaration(member_name) else {
            self.report(
                member.span.start,
                SemanticDiagnosticCode::UnresolvedTypeName,
                format!("module namespace '{namespace_name}' does not export '{member_name}'"),
            );
            return None;
        };
        self.declaration_type(declaration, member.span.start, member_name)
    }

    fn resolve_declaration_binding(
        &mut self,
        binding: ModuleBinding,
        byte_offset: usize,
        spelling: &str,
    ) -> Option<(ResolvedTypeName, usize)> {
        match binding {
            ModuleBinding::Declaration(declaration) => {
                self.declaration_type(declaration, byte_offset, spelling)
            }
            ModuleBinding::Namespace(_) => {
                self.report(
                    byte_offset,
                    SemanticDiagnosticCode::InvalidTypeName,
                    format!("module namespace '{spelling}' is not a type"),
                );
                None
            }
            ModuleBinding::HostFunction(_) => {
                self.report(
                    byte_offset,
                    SemanticDiagnosticCode::InvalidTypeName,
                    format!("host function '{spelling}' is not a type"),
                );
                None
            }
            ModuleBinding::EnumVariant { .. } => {
                self.report(
                    byte_offset,
                    SemanticDiagnosticCode::InvalidTypeName,
                    format!("enum variant '{spelling}' is not a type"),
                );
                None
            }
        }
    }

    fn declaration_type(
        &mut self,
        declaration: DeclarationId,
        byte_offset: usize,
        spelling: &str,
    ) -> Option<(ResolvedTypeName, usize)> {
        let Some(module) = self.graph.module(declaration.module) else {
            self.report(
                byte_offset,
                SemanticDiagnosticCode::InvalidSemanticInput,
                "type declaration refers to a module outside the current graph".to_owned(),
            );
            return None;
        };
        let Some(item) = module.syntax.items.get(declaration.item_index) else {
            self.report(
                byte_offset,
                SemanticDiagnosticCode::InvalidSemanticInput,
                "type declaration refers to an item outside its module".to_owned(),
            );
            return None;
        };
        let arity = match &item.kind {
            ItemKind::Struct(declaration) => declaration.type_parameters.len(),
            ItemKind::Enum(declaration) => declaration.type_parameters.len(),
            ItemKind::Interface(_) => 0,
            ItemKind::TypeAlias(declaration) => declaration.type_parameters.len(),
            _ => {
                self.report(
                    byte_offset,
                    SemanticDiagnosticCode::InvalidTypeName,
                    format!("'{spelling}' names a value declaration, not a type"),
                );
                return None;
            }
        };
        Some((ResolvedTypeName::Declaration(declaration), arity))
    }

    fn block(&mut self, block: &'graph Block) {
        for statement in &block.statements {
            self.statement(statement);
        }
    }

    fn statement(&mut self, statement: &'graph Stmt) {
        match &statement.kind {
            StmtKind::Block(block) | StmtKind::Defer(block) => self.block(block),
            StmtKind::Variable(variable) => self.variable(variable),
            StmtKind::Expression(expression) | StmtKind::Throw(expression) => {
                self.expression(expression)
            }
            StmtKind::If {
                condition,
                then_branch,
                else_branch,
                ..
            } => {
                self.expression(condition);
                self.block(then_branch);
                if let Some(else_branch) = else_branch {
                    self.statement(else_branch);
                }
            }
            StmtKind::While { condition, body } => {
                self.expression(condition);
                self.block(body);
            }
            StmtKind::For {
                initializer,
                condition,
                update,
                body,
            } => {
                if let Some(initializer) = initializer {
                    self.statement(initializer);
                }
                if let Some(condition) = condition {
                    self.expression(condition);
                }
                if let Some(update) = update {
                    self.expression(update);
                }
                self.block(body);
            }
            StmtKind::ForEach { iterable, body, .. } => {
                self.expression(iterable);
                self.block(body);
            }
            StmtKind::Match { value, arms } => {
                self.expression(value);
                for arm in arms {
                    self.block(&arm.body);
                }
            }
            StmtKind::Return(value) => {
                if let Some(value) = value {
                    self.expression(value);
                }
            }
            StmtKind::Break | StmtKind::Continue => {}
            StmtKind::Try { body, catches } => {
                self.block(body);
                for clause in catches {
                    if let Some(ty) = &clause.ty {
                        self.ty(ty);
                    }
                    self.block(&clause.body);
                }
            }
        }
    }

    fn expression(&mut self, expression: &'graph Expr) {
        match &expression.kind {
            ExprKind::Group(inner) | ExprKind::Unary { operand: inner, .. } => {
                self.expression(inner)
            }
            ExprKind::Number { .. }
            | ExprKind::String(_)
            | ExprKind::Bool(_)
            | ExprKind::Null
            | ExprKind::Undefined
            | ExprKind::Name(_) => {}
            ExprKind::Template(parts) => {
                for part in parts {
                    if let TemplatePart::Expression(expression) = part {
                        self.expression(expression);
                    }
                }
            }
            ExprKind::Array(elements) => {
                for element in elements {
                    self.expression(element);
                }
            }
            ExprKind::Object(properties) => {
                for (_, value) in properties {
                    self.expression(value);
                }
            }
            ExprKind::Function(function) => self.function_expression(function),
            ExprKind::Lambda {
                parameters, body, ..
            } => {
                for parameter in parameters {
                    self.parameter(parameter);
                }
                match body {
                    LambdaBody::Block(block) => self.block(block),
                    LambdaBody::Expression(expression) => self.expression(expression),
                }
            }
            ExprKind::Binary { left, right, .. } => {
                self.expression(left);
                self.expression(right);
            }
            ExprKind::Assign { target, value, .. } => {
                self.expression(target);
                self.expression(value);
            }
            ExprKind::Call { callee, arguments } => {
                self.expression(callee);
                for argument in arguments {
                    self.expression(argument);
                }
            }
            ExprKind::Member { receiver, .. } => self.expression(receiver),
            ExprKind::Index { receiver, index } => {
                self.expression(receiver);
                self.expression(index);
            }
            ExprKind::StructInit { name, fields } => {
                self.resolve_struct_init(*name);
                for (_, value) in fields {
                    self.expression(value);
                }
            }
            ExprKind::Cast { value, ty } => {
                self.expression(value);
                self.ty(ty);
            }
            ExprKind::Await(value) => self.expression(value),
            ExprKind::Match { value, arms } => {
                self.expression(value);
                for arm in arms {
                    self.expression(&arm.body);
                }
            }
            ExprKind::Conditional {
                condition,
                then_value,
                else_value,
            } => {
                self.expression(condition);
                self.expression(then_value);
                self.expression(else_value);
            }
        }
    }

    fn report(
        &mut self,
        byte_offset: usize,
        code: SemanticDiagnosticCode,
        message: impl Into<String>,
    ) {
        self.diagnostics.push(SemanticDiagnostic {
            path: self.path.to_path_buf(),
            byte_offset,
            code,
            message: message.into(),
        });
    }

    fn resolve_struct_init(&mut self, name: Name) {
        let spelling = self.syntax.name_text(name).to_owned();
        let Some((resolved, _)) = self.resolve_single(name) else {
            return;
        };
        let ResolvedTypeName::Declaration(declaration) = resolved else {
            self.report(
                name.span.start,
                SemanticDiagnosticCode::InvalidTypeName,
                format!("'{spelling}' is not a struct type"),
            );
            return;
        };
        let is_struct = self
            .graph
            .module(declaration.module)
            .and_then(|module| module.syntax.items.get(declaration.item_index))
            .is_some_and(|item| matches!(item.kind, ItemKind::Struct(_)));
        if !is_struct {
            self.report(
                name.span.start,
                SemanticDiagnosticCode::InvalidTypeName,
                format!("'{spelling}' is not a struct type"),
            );
            return;
        }
        self.references.insert(name.span, resolved);
    }
}

fn builtin_type(name: &str) -> Option<BuiltinType> {
    match name {
        "int" => Some(BuiltinType::Int),
        "float" => Some(BuiltinType::Float),
        "bool" => Some(BuiltinType::Bool),
        "string" => Some(BuiltinType::String),
        "Bytes" | "bytes" => Some(BuiltinType::Bytes),
        "void" => Some(BuiltinType::Void),
        "any" => Some(BuiltinType::Any),
        "object" => Some(BuiltinType::Object),
        "null" => Some(BuiltinType::Null),
        _ => None,
    }
}

#[derive(Clone, Copy)]
struct AliasEdge {
    target: DeclarationId,
    span: Span,
}

fn alias_cycle_diagnostics(
    graph: &ModuleGraph,
    resolutions: &[ModuleTypeResolution<'_>],
) -> Vec<SemanticDiagnostic> {
    let aliases = graph
        .modules()
        .iter()
        .flat_map(|module| {
            module
                .syntax
                .items
                .iter()
                .enumerate()
                .filter_map(move |(item_index, item)| {
                    matches!(item.kind, ItemKind::TypeAlias(_)).then_some(DeclarationId {
                        module: module.id,
                        item_index,
                    })
                })
        })
        .collect::<HashSet<_>>();
    if aliases.is_empty() {
        return Vec::new();
    }

    let mut declarations = aliases.iter().copied().collect::<Vec<_>>();
    declarations.sort_by_key(|declaration| (declaration.module, declaration.item_index));
    let mut edges_by_alias = HashMap::<DeclarationId, Vec<AliasEdge>>::new();
    for declaration in &declarations {
        let module = &graph.modules()[declaration.module.index()];
        let ItemKind::TypeAlias(alias) = &module.syntax.items[declaration.item_index].kind else {
            continue;
        };
        let mut edges = Vec::new();
        collect_alias_references(
            &alias.ty,
            &resolutions[declaration.module.index()].references,
            &aliases,
            &mut edges,
        );
        edges.sort_by_key(|edge| (edge.target.module, edge.target.item_index, edge.span.start));
        edges_by_alias.insert(*declaration, edges);
    }

    let mut states = HashMap::<DeclarationId, u8>::new();
    let mut reported = HashSet::new();
    let mut diagnostics = Vec::new();
    for declaration in declarations {
        if states.get(&declaration).copied().unwrap_or(0) == 0 {
            visit_alias(
                declaration,
                graph,
                &edges_by_alias,
                &mut states,
                &mut reported,
                &mut diagnostics,
            );
        }
    }
    diagnostics
}

fn collect_alias_references(
    ty: &Type,
    references: &HashMap<Span, ResolvedTypeName>,
    aliases: &HashSet<DeclarationId>,
    output: &mut Vec<AliasEdge>,
) {
    match &ty.kind {
        TypeKind::Name(_) => {
            if let Some(ResolvedTypeName::Declaration(target)) = references.get(&ty.span)
                && aliases.contains(target)
            {
                output.push(AliasEdge {
                    target: *target,
                    span: ty.span,
                });
            }
        }
        TypeKind::Apply { arguments, .. } => {
            if let Some(ResolvedTypeName::Declaration(target)) = references.get(&ty.span)
                && aliases.contains(target)
            {
                output.push(AliasEdge {
                    target: *target,
                    span: ty.span,
                });
            }
            for argument in arguments {
                collect_alias_references(argument, references, aliases, output);
            }
        }
        TypeKind::Array(element) | TypeKind::Pointer(element) | TypeKind::Optional(element) => {
            collect_alias_references(element, references, aliases, output);
        }
        TypeKind::Union(members) => {
            for member in members {
                collect_alias_references(member, references, aliases, output);
            }
        }
        TypeKind::Function { parameters, result } => {
            for parameter in parameters {
                collect_alias_references(parameter, references, aliases, output);
            }
            collect_alias_references(result, references, aliases, output);
        }
    }
}

fn visit_alias(
    declaration: DeclarationId,
    graph: &ModuleGraph,
    edges: &HashMap<DeclarationId, Vec<AliasEdge>>,
    states: &mut HashMap<DeclarationId, u8>,
    reported: &mut HashSet<(DeclarationId, DeclarationId, usize)>,
    diagnostics: &mut Vec<SemanticDiagnostic>,
) {
    states.insert(declaration, 1);
    let mut frames = vec![(declaration, 0usize)];
    while let Some((current, next_edge)) = frames.last_mut() {
        let edge = edges
            .get(current)
            .and_then(|outgoing| outgoing.get(*next_edge))
            .copied();
        let Some(edge) = edge else {
            let (finished, _) = frames.pop().expect("the current DFS frame exists");
            states.insert(finished, 2);
            continue;
        };
        *next_edge += 1;

        match states.get(&edge.target).copied().unwrap_or(0) {
            0 => {
                states.insert(edge.target, 1);
                frames.push((edge.target, 0));
            }
            1 if reported.insert((current.to_owned(), edge.target, edge.span.start)) => {
                let module = &graph.modules()[current.module.index()];
                let source_name = item_name(module, current.item_index);
                let target_module = &graph.modules()[edge.target.module.index()];
                let target_name = item_name(target_module, edge.target.item_index);
                diagnostics.push(SemanticDiagnostic {
                    path: module.path.clone(),
                    byte_offset: edge.span.start,
                    code: SemanticDiagnosticCode::RecursiveTypeAlias,
                    message: format!(
                        "recursive type alias '{source_name}' refers to '{target_name}'; use a nominal struct or enum for recursive types"
                    ),
                });
            }
            _ => {}
        }
    }
}

fn item_name(module: &crate::module_graph::SourceModule, item_index: usize) -> String {
    match &module.syntax.items[item_index].kind {
        ItemKind::TypeAlias(alias) => module.syntax.name_text(alias.name).to_owned(),
        _ => "<invalid type alias>".to_owned(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::module_graph::{CanonicalSourcePath, ModuleResolver, ResolvedModule};
    use crate::semantic::{LocalBindingId, resolve_module_symbols};
    use crate::source_parser::VjSourceParser;
    use std::fs;
    use std::sync::atomic::{AtomicUsize, Ordering};

    static NEXT_TEMP_ID: AtomicUsize = AtomicUsize::new(0);

    struct TempTree(PathBuf);

    impl TempTree {
        fn new() -> Self {
            let id = NEXT_TEMP_ID.fetch_add(1, Ordering::Relaxed);
            let path =
                std::env::temp_dir().join(format!("vj-type-resolver-{}-{id}", std::process::id()));
            fs::create_dir_all(&path).unwrap();
            Self(path)
        }

        fn write(&self, relative: &str, source: &str) -> PathBuf {
            let path = self.0.join(relative);
            fs::create_dir_all(path.parent().unwrap()).unwrap();
            fs::write(&path, source).unwrap();
            path
        }

        fn graph(&self, entry: &Path) -> ModuleGraph {
            ModuleGraph::load(entry, &VjSourceParser, &RelativeResolver).unwrap()
        }
    }

    impl Drop for TempTree {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }

    struct RelativeResolver;

    impl ModuleResolver for RelativeResolver {
        fn resolve(&self, importer: &Path, specifier: &str) -> Result<ResolvedModule, String> {
            let mut path = importer
                .parent()
                .ok_or_else(|| "importer has no parent".to_owned())?
                .join(specifier);
            if path.extension().is_none() {
                path.set_extension("vj");
            }
            CanonicalSourcePath::resolve(&path)
                .map_err(|error| format!("could not resolve {}: {error}", path.display()))
                .map(ResolvedModule::Source)
        }
    }

    fn resolve(
        graph: &ModuleGraph,
    ) -> Result<Vec<ModuleTypeResolution<'_>>, Vec<SemanticDiagnostic>> {
        let symbols = resolve_module_symbols(graph).unwrap();
        resolve_type_names(graph, &symbols)
    }

    #[test]
    fn resolves_builtin_generic_and_alias_type_names_in_uncalled_bodies() {
        crate::isolate_test!(
            resolves_builtin_generic_and_alias_type_names_in_uncalled_bodies,
            __isolated_body_resolves_builtin_generic_and_alias_type_names_in_uncalled_bodies
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_resolves_builtin_generic_and_alias_type_names_in_uncalled_bodies() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "struct Box<T> { value: T }\ntype Maybe<T> = T?\nfunc unused<T>(value: Box<T>) -> Maybe<T> { let fallback: any = null; }\n",
        );
        let graph = tree.graph(&entry);

        let resolved = resolve(&graph).unwrap();

        assert_eq!(resolved.len(), 1);
        assert_eq!(resolved[0].references.len(), 7);
        assert!(
            resolved[0]
                .references
                .values()
                .any(|name| matches!(name, ResolvedTypeName::Builtin(BuiltinType::Any)))
        );
        assert_eq!(
            resolved[0]
                .references
                .values()
                .filter(|name| matches!(name, ResolvedTypeName::Variable(_)))
                .count(),
            4
        );
    }

    #[test]
    fn builtin_types_remain_visible_beside_same_named_module_namespaces() {
        crate::isolate_test!(
            builtin_types_remain_visible_beside_same_named_module_namespaces,
            __isolated_body_builtin_types_remain_visible_beside_same_named_module_namespaces
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_builtin_types_remain_visible_beside_same_named_module_namespaces() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import string from \"./stringTools.vj\"\nfunc echo(value: string) -> string { return string.echo(value); }\nfunc preserve<string>(value: string) -> string { return value; }\n",
        );
        tree.write(
            "stringTools.vj",
            "export func echo(value: string) -> string { return value; }\n",
        );
        let graph = tree.graph(&entry);

        let resolved = resolve(&graph).unwrap();
        assert_eq!(
            resolved[0]
                .references
                .values()
                .filter(|name| matches!(name, ResolvedTypeName::Builtin(BuiltinType::String)))
                .count(),
            2
        );
        assert_eq!(
            resolved[0]
                .references
                .values()
                .filter(|name| matches!(name, ResolvedTypeName::Variable(_)))
                .count(),
            2
        );

        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap();
    }

    #[test]
    fn contextual_generic_enum_constructors_use_expected_type_arguments() {
        crate::isolate_test!(
            contextual_generic_enum_constructors_use_expected_type_arguments,
            __isolated_body_contextual_generic_enum_constructors_use_expected_type_arguments
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_contextual_generic_enum_constructors_use_expected_type_arguments() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "enum Outcome<T, E> { Okay(T), Failed(E) }\nfunc success() -> Outcome<string, int> { return Outcome::Okay(\"ok\"); }\nfunc failure() -> Outcome<string, int> { return Outcome::Failed(1); }\n",
        );
        let graph = tree.graph(&entry);

        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap();
    }

    #[test]
    fn checks_hot_async_calls_as_tasks_and_awaits_them_in_async_functions() {
        crate::isolate_test!(
            checks_hot_async_calls_as_tasks_and_awaits_them_in_async_functions,
            __isolated_body_checks_hot_async_calls_as_tasks_and_awaits_them_in_async_functions
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_checks_hot_async_calls_as_tasks_and_awaits_them_in_async_functions() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "async func fetch() -> int { return 42; }\nasync func combine() -> int { return await fetch() + 1; }\nfunc expose() -> Task<int> { return fetch(); }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();

        crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap();

        let expose = DeclarationId {
            module: graph.entry(),
            item_index: 2,
        };
        let result = analysis.function_signatures.get(expose).unwrap().result;
        let crate::types::TypeKind::Task(inner) = analysis.types.get(result).unwrap() else {
            panic!("async function calls must produce Task<T>");
        };
        assert_eq!(
            analysis.types.get(*inner).unwrap(),
            &crate::types::TypeKind::Builtin(BuiltinType::Int)
        );
    }

    #[test]
    fn statically_checks_struct_field_sets_and_types() {
        crate::isolate_test!(
            statically_checks_struct_field_sets_and_types,
            __isolated_body_statically_checks_struct_field_sets_and_types
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_statically_checks_struct_field_sets_and_types() {
        let invalid_sources = [
            (
                "struct Pair { left: int, right: int }\nfunc main() -> int { let pair: Pair = Pair { left: 1 }; return pair.left; }\n",
                SemanticDiagnosticCode::TypeMismatch,
            ),
            (
                "struct Pair { left: int }\nfunc main() -> int { let pair: Pair = Pair { right: 1 }; return 0; }\n",
                SemanticDiagnosticCode::UnresolvedValueName,
            ),
            (
                "struct Pair { left: int }\nfunc main() -> int { let pair: Pair = Pair { left: 1, left: 2 }; return pair.left; }\n",
                SemanticDiagnosticCode::TypeMismatch,
            ),
            (
                "struct Pair { left: int }\nfunc main() -> int { let pair: Pair = Pair { left: \"wrong\" }; return pair.left; }\n",
                SemanticDiagnosticCode::TypeMismatch,
            ),
        ];
        for (index, (source, expected_code)) in invalid_sources.iter().enumerate() {
            let tree = TempTree::new();
            let entry = tree.write(&format!("invalid{index}.vj"), source);
            let graph = tree.graph(&entry);
            let mut analysis = crate::module_analysis::analyze_modules(
                &graph,
                &crate::semantic::PreludeSymbols::default(),
            )
            .unwrap();
            let diagnostics = crate::body_analysis::analyze_bodies(&graph, &mut analysis)
                .expect_err("invalid struct initializer must fail complete static checking");
            assert!(
                diagnostics
                    .iter()
                    .any(|diagnostic| diagnostic.code == *expected_code)
            );
        }

        let tree = TempTree::new();
        let entry = tree.write(
            "duplicateField.vj",
            "struct Pair { left: int, left: int }\nfunc main() -> int { return 0; }\n",
        );
        let graph = tree.graph(&entry);
        let diagnostics = match crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        ) {
            Ok(_) => panic!("duplicate declarations in a struct layout must fail early"),
            Err(diagnostics) => diagnostics,
        };
        assert!(
            diagnostics.iter().any(|diagnostic| {
                diagnostic.code == SemanticDiagnosticCode::DuplicateStructField
            })
        );
    }

    #[test]
    fn statically_checks_typed_lambdas_with_lexical_captures() {
        crate::isolate_test!(
            statically_checks_typed_lambdas_with_lexical_captures,
            __isolated_body_statically_checks_typed_lambdas_with_lexical_captures
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_statically_checks_typed_lambdas_with_lexical_captures() {
        let valid_tree = TempTree::new();
        let valid_entry = valid_tree.write(
            "main.vj",
            "func make(root: int) -> void { let transform: (int) -> int = (value: int) => value + root; }\n",
        );
        let valid_graph = valid_tree.graph(&valid_entry);
        let mut valid_analysis = crate::module_analysis::analyze_modules(
            &valid_graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        crate::body_analysis::analyze_bodies(&valid_graph, &mut valid_analysis).unwrap();

        let invalid_tree = TempTree::new();
        let invalid_entry = invalid_tree.write(
            "main.vj",
            "func make(root: int) -> void { let transform: (int) -> string = (value: int) => value + root; }\n",
        );
        let invalid_graph = invalid_tree.graph(&invalid_entry);
        let mut invalid_analysis = crate::module_analysis::analyze_modules(
            &invalid_graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let diagnostics =
            crate::body_analysis::analyze_bodies(&invalid_graph, &mut invalid_analysis)
                .unwrap_err();
        assert!(
            diagnostics
                .iter()
                .any(|diagnostic| { diagnostic.code == SemanticDiagnosticCode::TypeMismatch })
        );
    }

    #[test]
    fn rejects_await_outside_async_functions_and_non_task_operands() {
        crate::isolate_test!(
            rejects_await_outside_async_functions_and_non_task_operands,
            __isolated_body_rejects_await_outside_async_functions_and_non_task_operands
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_rejects_await_outside_async_functions_and_non_task_operands() {
        let tree = TempTree::new();
        let entry = tree.write(
            "syncAwait.vj",
            "async func fetch() -> int { return 42; }\nfunc invalid() -> int { return await fetch(); }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let sync_diagnostics =
            crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap_err();
        assert!(
            sync_diagnostics.iter().any(|diagnostic| {
                diagnostic.code == SemanticDiagnosticCode::InvalidAwaitContext
            })
        );

        let entry = tree.write(
            "nonTaskAwait.vj",
            "async func invalid() -> int { return await 42; }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let operand_diagnostics =
            crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap_err();
        assert!(
            operand_diagnostics
                .iter()
                .any(|diagnostic| diagnostic.code == SemanticDiagnosticCode::AwaitNonTask)
        );

        let entry = tree.write(
            "unawaitedTask.vj",
            "async func fetch() -> int { return 42; }\nfunc invalid() -> int { return fetch(); }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let return_diagnostics =
            crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap_err();
        assert!(
            return_diagnostics
                .iter()
                .any(|diagnostic| diagnostic.code == SemanticDiagnosticCode::TypeMismatch)
        );
    }

    #[test]
    fn task_types_are_distinct_and_can_be_lowered_from_host_signatures() {
        crate::isolate_test!(
            task_types_are_distinct_and_can_be_lowered_from_host_signatures,
            __isolated_body_task_types_are_distinct_and_can_be_lowered_from_host_signatures
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_task_types_are_distinct_and_can_be_lowered_from_host_signatures() {
        let mut types = crate::types::TypeStore::new().unwrap();
        let int = types
            .intern(crate::types::TypeKind::Builtin(BuiltinType::Int))
            .unwrap();
        let task = types.intern(crate::types::TypeKind::Task(int)).unwrap();
        let host_task = crate::signatures::lower_external_signature(
            &crate::types::ExternalFunctionSignature {
                parameters: Vec::new(),
                result: crate::types::ExternalType::Task(Box::new(
                    crate::types::ExternalType::Builtin(BuiltinType::Int),
                )),
            },
            &mut types,
        )
        .unwrap();
        let crate::types::TypeKind::Function { result, .. } = types.get(host_task).unwrap() else {
            panic!("host declaration must lower to a function type");
        };
        assert_eq!(*result, task);
        assert_ne!(int, task);
    }

    #[test]
    fn resolves_exported_qualified_types_and_rejects_private_members() {
        crate::isolate_test!(
            resolves_exported_qualified_types_and_rejects_private_members,
            __isolated_body_resolves_exported_qualified_types_and_rejects_private_members
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_resolves_exported_qualified_types_and_rejects_private_members() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import * as types from \"./types.vj\"\nfunc unused(value: types.Payload<string>) -> void {}\n",
        );
        tree.write(
            "types.vj",
            "export struct Payload<T> { value: T }\nstruct Private {}\n",
        );
        let graph = tree.graph(&entry);

        let resolved = resolve(&graph).unwrap();
        let payload = match graph.modules()[1].syntax.items[0].kind {
            ItemKind::Struct(_) => DeclarationId {
                module: graph.modules()[1].id,
                item_index: 0,
            },
            _ => panic!("expected exported type declaration"),
        };
        assert!(
            resolved[0]
                .references
                .values()
                .any(|name| *name == ResolvedTypeName::Declaration(payload))
        );

        let private_entry = tree.write(
            "private.vj",
            "import * as types from \"./types.vj\"\nfunc unused(value: types.Private) -> void {}\n",
        );
        let private_graph = tree.graph(&private_entry);
        let diagnostics = resolve(&private_graph).unwrap_err();
        assert_eq!(
            diagnostics[0].code,
            SemanticDiagnosticCode::UnresolvedTypeName
        );
    }

    #[test]
    fn reports_unknown_non_type_and_wrong_type_argument_count() {
        crate::isolate_test!(
            reports_unknown_non_type_and_wrong_type_argument_count,
            __isolated_body_reports_unknown_non_type_and_wrong_type_argument_count
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_reports_unknown_non_type_and_wrong_type_argument_count() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "func value() -> void {}\nstruct Pair<T, U> {}\nfunc unused(a: Missing, b: Pair<int>, c: Pair, d: value) -> void {}\n",
        );
        let graph = tree.graph(&entry);

        let diagnostics = resolve(&graph).unwrap_err();

        assert_eq!(
            diagnostics
                .iter()
                .map(|diagnostic| diagnostic.code)
                .collect::<Vec<_>>(),
            [
                SemanticDiagnosticCode::UnresolvedTypeName,
                SemanticDiagnosticCode::TypeArgumentCount,
                SemanticDiagnosticCode::TypeArgumentCount,
                SemanticDiagnosticCode::InvalidTypeName,
            ]
        );
    }

    #[test]
    fn type_parameter_identity_is_scoped_to_its_declaration() {
        crate::isolate_test!(
            type_parameter_identity_is_scoped_to_its_declaration,
            __isolated_body_type_parameter_identity_is_scoped_to_its_declaration
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_type_parameter_identity_is_scoped_to_its_declaration() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "func first<T>(value: T) -> T {}\nfunc second<T>(value: T) -> T {}\n",
        );
        let graph = tree.graph(&entry);

        let resolved = resolve(&graph).unwrap();

        let mut variables = resolved[0]
            .references
            .values()
            .filter_map(|name| match name {
                ResolvedTypeName::Variable(variable) => Some(*variable),
                _ => None,
            })
            .collect::<Vec<_>>();
        variables.sort_by_key(|variable| variable.owner().item_index);
        assert_eq!(variables.len(), 4);
        assert_ne!(variables[0].owner(), variables[2].owner());
        assert_eq!(variables[0].ordinal(), variables[2].ordinal());
    }

    #[test]
    fn diagnoses_duplicate_type_parameters_and_does_not_publish_partial_results() {
        crate::isolate_test!(diagnoses_duplicate_type_parameters_and_does_not_publish_partial_results, __isolated_body_diagnoses_duplicate_type_parameters_and_does_not_publish_partial_results);
    }

    #[allow(dead_code)]
    fn __isolated_body_diagnoses_duplicate_type_parameters_and_does_not_publish_partial_results() {
        let tree = TempTree::new();
        let entry = tree.write("main.vj", "func duplicate<T, T>(value: T) -> T {}\n");
        let graph = tree.graph(&entry);

        let diagnostics = resolve(&graph).unwrap_err();

        assert_eq!(diagnostics.len(), 1);
        assert_eq!(
            diagnostics[0].code,
            SemanticDiagnosticCode::DuplicateTypeParameter
        );
    }

    #[test]
    fn resolves_struct_construction_names_and_rejects_value_constructors() {
        crate::isolate_test!(
            resolves_struct_construction_names_and_rejects_value_constructors,
            __isolated_body_resolves_struct_construction_names_and_rejects_value_constructors
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_resolves_struct_construction_names_and_rejects_value_constructors() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "struct Point { x: int }\nfunc make() -> Point { return Point { x: 1 }; }\nfunc Widget() -> void {}\nfunc invalid() -> void { let point = Widget {}; }\n",
        );
        let graph = tree.graph(&entry);

        let diagnostics = resolve(&graph).unwrap_err();

        assert_eq!(diagnostics.len(), 1);
        assert_eq!(diagnostics[0].code, SemanticDiagnosticCode::InvalidTypeName);
        assert!(diagnostics[0].message.contains("not a type"));
    }

    #[test]
    fn rejects_direct_mutual_and_structurally_guarded_alias_cycles() {
        crate::isolate_test!(
            rejects_direct_mutual_and_structurally_guarded_alias_cycles,
            __isolated_body_rejects_direct_mutual_and_structurally_guarded_alias_cycles
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_rejects_direct_mutual_and_structurally_guarded_alias_cycles() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "type Direct = Direct\ntype First = Second\ntype Second = [First]\ntype Guarded<T> = [Guarded<T>]\n",
        );
        let graph = tree.graph(&entry);

        let diagnostics = resolve(&graph).unwrap_err();

        assert_eq!(
            diagnostics
                .iter()
                .filter(|diagnostic| diagnostic.code == SemanticDiagnosticCode::RecursiveTypeAlias)
                .count(),
            3
        );
    }

    #[test]
    fn rejects_cross_module_transparent_alias_cycles() {
        crate::isolate_test!(
            rejects_cross_module_transparent_alias_cycles,
            __isolated_body_rejects_cross_module_transparent_alias_cycles
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_rejects_cross_module_transparent_alias_cycles() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import * as types from \"./types.vj\"\nexport type First = types.Second\n",
        );
        tree.write(
            "types.vj",
            "import { First } from \"./main.vj\"\nexport type Second = First\n",
        );
        let graph = tree.graph(&entry);

        let diagnostics = resolve(&graph).unwrap_err();

        assert!(
            diagnostics.iter().any(|diagnostic| {
                diagnostic.code == SemanticDiagnosticCode::RecursiveTypeAlias
            })
        );
    }

    #[test]
    fn resolves_long_transparent_alias_chains_without_an_arbitrary_depth_limit() {
        crate::isolate_test!(
            resolves_long_transparent_alias_chains_without_an_arbitrary_depth_limit,
            __isolated_body_resolves_long_transparent_alias_chains_without_an_arbitrary_depth_limit
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_resolves_long_transparent_alias_chains_without_an_arbitrary_depth_limit() {
        let tree = TempTree::new();
        let mut source = String::new();
        for index in 0..1_100 {
            let target = if index + 1 == 1_100 {
                "int".to_owned()
            } else {
                format!("Alias{}", index + 1)
            };
            source.push_str(&format!("type Alias{index} = {target}\n"));
        }
        let entry = tree.write("main.vj", &source);
        let graph = tree.graph(&entry);

        let resolved = resolve(&graph).unwrap();

        assert_eq!(resolved.len(), 1);
        assert_eq!(resolved[0].references.len(), 1_100);
    }

    #[test]
    fn accepts_recursive_nominal_types_through_dynamic_arrays() {
        crate::isolate_test!(
            accepts_recursive_nominal_types_through_dynamic_arrays,
            __isolated_body_accepts_recursive_nominal_types_through_dynamic_arrays
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_accepts_recursive_nominal_types_through_dynamic_arrays() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "enum JsonValue { Array([JsonValue]) }\nstruct Node { children: [Node] }\ntype JsonValueOrNull = JsonValue?\n",
        );
        let graph = tree.graph(&entry);

        let resolved = resolve(&graph).unwrap();

        assert_eq!(resolved.len(), 1);
        assert_eq!(resolved[0].references.len(), 3);
    }

    #[test]
    fn validates_deep_finite_nominal_layouts_without_a_fixed_recursion_limit() {
        crate::isolate_test!(
            validates_deep_finite_nominal_layouts_without_a_fixed_recursion_limit,
            __isolated_body_validates_deep_finite_nominal_layouts_without_a_fixed_recursion_limit
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_validates_deep_finite_nominal_layouts_without_a_fixed_recursion_limit() {
        let tree = TempTree::new();
        let mut source = String::from("struct Node0 { value: int }\n");
        for index in 1..1_100 {
            source.push_str(&format!(
                "struct Node{index} {{ child: Node{} }}\n",
                index - 1
            ));
        }
        let entry = tree.write("main.vj", &source);
        let graph = tree.graph(&entry);
        let resolutions = resolve(&graph).unwrap();
        let mut store = crate::types::TypeStore::new().unwrap();

        crate::type_layout::validate_finite_layouts(&graph, &resolutions, &mut store).unwrap();
    }

    #[test]
    fn lowers_transparent_generic_aliases_to_canonical_types() {
        crate::isolate_test!(
            lowers_transparent_generic_aliases_to_canonical_types,
            __isolated_body_lowers_transparent_generic_aliases_to_canonical_types
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_lowers_transparent_generic_aliases_to_canonical_types() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "type Sequence<T> = [T]\ntype MaybeSequence<T> = Sequence<T>?\ntype IntSequence = MaybeSequence<int>\nfunc consume(value: IntSequence, direct: [int]?) -> void {}\n",
        );
        let graph = tree.graph(&entry);
        let resolutions = resolve(&graph).unwrap();
        let definitions =
            crate::type_definitions::TypeDefinitionTable::new(&graph, &resolutions).unwrap();
        let mut store = crate::types::TypeStore::new().unwrap();
        let ItemKind::Function(function) = &graph.modules()[0].syntax.items[3].kind else {
            panic!("expected function declaration");
        };
        let source_type = function.parameters[0].ty.as_ref().unwrap();

        let lowered = definitions
            .lower(graph.entry(), source_type, &mut store)
            .unwrap();
        let direct = definitions
            .lower(
                graph.entry(),
                function.parameters[1].ty.as_ref().unwrap(),
                &mut store,
            )
            .unwrap();

        assert_eq!(lowered, direct);
        let crate::types::TypeKind::Optional(sequence) = store.get(lowered).unwrap() else {
            panic!("expected optional alias target");
        };
        let crate::types::TypeKind::Array(element) = store.get(*sequence).unwrap() else {
            panic!("expected array alias target");
        };
        assert_eq!(
            store.get(*element).unwrap(),
            &crate::types::TypeKind::Builtin(BuiltinType::Int)
        );
        assert_eq!(store.len(), 3);
    }

    #[test]
    fn lowers_recursive_nominals_without_expanding_their_fields() {
        crate::isolate_test!(
            lowers_recursive_nominals_without_expanding_their_fields,
            __isolated_body_lowers_recursive_nominals_without_expanding_their_fields
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_lowers_recursive_nominals_without_expanding_their_fields() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "struct Node { children: [Node] }\nenum JsonValue { Array([JsonValue]) }\nfunc consume(value: Node) -> JsonValue { }\n",
        );
        let graph = tree.graph(&entry);
        let resolutions = resolve(&graph).unwrap();
        let definitions =
            crate::type_definitions::TypeDefinitionTable::new(&graph, &resolutions).unwrap();
        let mut store = crate::types::TypeStore::new().unwrap();
        let ItemKind::Function(function) = &graph.modules()[0].syntax.items[2].kind else {
            panic!("expected function declaration");
        };

        let lowered = definitions
            .lower(
                graph.entry(),
                function.parameters[0].ty.as_ref().unwrap(),
                &mut store,
            )
            .unwrap();

        assert_eq!(
            store.get(lowered).unwrap(),
            &crate::types::TypeKind::Nominal {
                declaration: DeclarationId {
                    module: graph.entry(),
                    item_index: 0,
                },
                arguments: Vec::new(),
            }
        );
    }

    #[test]
    fn rejects_inline_recursive_nominal_layouts() {
        crate::isolate_test!(
            rejects_inline_recursive_nominal_layouts,
            __isolated_body_rejects_inline_recursive_nominal_layouts
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_rejects_inline_recursive_nominal_layouts() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "struct Direct { next: Direct }\nstruct OptionalEdge { next: OptionalEdge? }\ntype DirectAlias = Aliased\nstruct Aliased { next: DirectAlias }\nstruct Left { right: Right }\nstruct Right { left: Left }\n",
        );
        let graph = tree.graph(&entry);
        let resolutions = resolve(&graph).unwrap();
        let mut store = crate::types::TypeStore::new().unwrap();

        let diagnostics =
            crate::type_layout::validate_finite_layouts(&graph, &resolutions, &mut store)
                .unwrap_err();

        assert_eq!(
            diagnostics
                .iter()
                .filter(|diagnostic| {
                    diagnostic.code == SemanticDiagnosticCode::InfiniteTypeSize
                })
                .count(),
            5
        );
    }

    #[test]
    fn accepts_reference_broken_and_finite_generic_layouts() {
        crate::isolate_test!(
            accepts_reference_broken_and_finite_generic_layouts,
            __isolated_body_accepts_reference_broken_and_finite_generic_layouts
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_accepts_reference_broken_and_finite_generic_layouts() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "type Link<T> = *T\nstruct Node<T> { value: T, children: [Node<T>], parent: Link<Node<T> >, callback: func(Node<T>) -> void }\nstruct Nested { value: Node<Node<int> > }\nenum JsonValue { Array([JsonValue]) }\n",
        );
        let graph = tree.graph(&entry);
        let resolutions = resolve(&graph).unwrap();
        let mut store = crate::types::TypeStore::new().unwrap();

        crate::type_layout::validate_finite_layouts(&graph, &resolutions, &mut store).unwrap();
    }

    #[test]
    fn rejects_generic_layout_recursion_that_grows_type_arguments() {
        crate::isolate_test!(
            rejects_generic_layout_recursion_that_grows_type_arguments,
            __isolated_body_rejects_generic_layout_recursion_that_grows_type_arguments
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_rejects_generic_layout_recursion_that_grows_type_arguments() {
        let tree = TempTree::new();
        let entry = tree.write("main.vj", "struct Growing<T> { next: Growing<[T]> }\n");
        let graph = tree.graph(&entry);
        let resolutions = resolve(&graph).unwrap();
        let mut store = crate::types::TypeStore::new().unwrap();

        let diagnostics =
            crate::type_layout::validate_finite_layouts(&graph, &resolutions, &mut store)
                .unwrap_err();

        assert_eq!(diagnostics.len(), 1);
        assert_eq!(
            diagnostics[0].code,
            SemanticDiagnosticCode::InfiniteTypeSize
        );
    }

    #[test]
    fn reports_cross_module_layout_recursion_at_the_referencing_source() {
        crate::isolate_test!(
            reports_cross_module_layout_recursion_at_the_referencing_source,
            __isolated_body_reports_cross_module_layout_recursion_at_the_referencing_source
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_reports_cross_module_layout_recursion_at_the_referencing_source() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import * as types from \"./types.vj\"\nexport struct Local { remote: types.Remote }\n",
        );
        tree.write(
            "types.vj",
            "import { Local } from \"./main.vj\"\nexport struct Remote { local: Local }\n",
        );
        let graph = tree.graph(&entry);
        let resolutions = resolve(&graph).unwrap();
        let mut store = crate::types::TypeStore::new().unwrap();

        let diagnostics =
            crate::type_layout::validate_finite_layouts(&graph, &resolutions, &mut store)
                .unwrap_err();

        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == SemanticDiagnosticCode::InfiniteTypeSize
                && diagnostic.path.ends_with("types.vj")
        }));
    }

    #[test]
    fn module_analysis_publishes_only_a_complete_declaration_result() {
        crate::isolate_test!(
            module_analysis_publishes_only_a_complete_declaration_result,
            __isolated_body_module_analysis_publishes_only_a_complete_declaration_result
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_module_analysis_publishes_only_a_complete_declaration_result() {
        let valid_tree = TempTree::new();
        let valid_entry = valid_tree.write(
            "main.vj",
            "type Children<T> = [T]\nstruct Node { children: Children<Node> }\n",
        );
        let valid_graph = valid_tree.graph(&valid_entry);

        let analysis = crate::module_analysis::analyze_modules(
            &valid_graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();

        assert_eq!(analysis.module_symbols.len(), 1);
        assert_eq!(analysis.type_names.len(), 1);
        assert!(!analysis.types.is_empty());

        let invalid_tree = TempTree::new();
        let invalid_entry = invalid_tree.write("main.vj", "struct Infinite { child: Infinite }\n");
        let invalid_graph = invalid_tree.graph(&invalid_entry);

        let Err(diagnostics) = crate::module_analysis::analyze_modules(
            &invalid_graph,
            &crate::semantic::PreludeSymbols::default(),
        ) else {
            panic!("invalid declaration graph was published");
        };

        assert!(
            diagnostics
                .iter()
                .any(|diagnostic| { diagnostic.code == SemanticDiagnosticCode::InfiniteTypeSize })
        );
    }

    #[test]
    fn module_analysis_lowers_signature_and_local_annotation_roots() {
        crate::isolate_test!(
            module_analysis_lowers_signature_and_local_annotation_roots,
            __isolated_body_module_analysis_lowers_signature_and_local_annotation_roots
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_module_analysis_lowers_signature_and_local_annotation_roots() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "type Text = string\nfunc use(value: Text) -> void { let local: Text = value; }\n",
        );
        let graph = tree.graph(&entry);

        let analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();

        assert_eq!(analysis.type_names[0].type_roots.len(), 4);
        assert_eq!(analysis.lowered_type_roots[0].len(), 4);
        assert_eq!(analysis.types.len(), 2);

        let roots = &analysis.type_names[0].type_roots;
        let lowered = &analysis.lowered_type_roots[0];
        assert_eq!(lowered[&roots[1].span], lowered[&roots[3].span]);

        let signature = analysis
            .function_signatures
            .get(DeclarationId {
                module: graph.entry(),
                item_index: 1,
            })
            .unwrap();
        assert_eq!(signature.parameters.len(), 1);
        assert_eq!(signature.parameters[0].ty, lowered[&roots[1].span]);
        assert_eq!(signature.result, lowered[&roots[2].span]);
    }

    #[test]
    fn module_analysis_rejects_named_functions_without_parameter_types() {
        crate::isolate_test!(
            module_analysis_rejects_named_functions_without_parameter_types,
            __isolated_body_module_analysis_rejects_named_functions_without_parameter_types
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_module_analysis_rejects_named_functions_without_parameter_types() {
        let tree = TempTree::new();
        let entry = tree.write("main.vj", "func invalid(value) -> void { return; }\n");
        let graph = tree.graph(&entry);

        let Err(diagnostics) = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        ) else {
            panic!("function without an explicit parameter type was published");
        };

        assert!(
            diagnostics.iter().any(|diagnostic| {
                diagnostic.code == SemanticDiagnosticCode::MissingParameterType
            })
        );
    }

    #[test]
    fn body_analysis_checks_forward_calls_locals_operators_conditions_and_returns() {
        crate::isolate_test!(body_analysis_checks_forward_calls_locals_operators_conditions_and_returns, __isolated_body_body_analysis_checks_forward_calls_locals_operators_conditions_and_returns);
    }

    #[allow(dead_code)]
    fn __isolated_body_body_analysis_checks_forward_calls_locals_operators_conditions_and_returns()
    {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "func main() -> int { let result: int = add(1, 2); if result > 0 { return result; } else { return 0; } }\nfunc add(left: int, right: int) -> int { return left + right; }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();

        let checked = crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap();

        assert_eq!(checked.modules.len(), 1);
        assert_eq!(checked.modules[0].module, graph.entry());
        assert!(!checked.modules[0].expression_types.is_empty());
    }

    #[test]
    fn array_for_in_checks_element_type_and_keeps_binding_immutable() {
        crate::isolate_test!(
            array_for_in_checks_element_type_and_keeps_binding_immutable,
            __isolated_body_array_for_in_checks_element_type_and_keeps_binding_immutable
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_array_for_in_checks_element_type_and_keeps_binding_immutable() {
        let valid_tree = TempTree::new();
        let valid_entry = valid_tree.write(
            "main.vj",
            "func total(values: [int]) -> int { let mut result: int = 0; for value in values { result = result + value; } return result; }\n",
        );
        let valid_graph = valid_tree.graph(&valid_entry);
        let mut valid_analysis = crate::module_analysis::analyze_modules(
            &valid_graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        crate::body_analysis::analyze_bodies(&valid_graph, &mut valid_analysis).unwrap();

        let non_array_tree = TempTree::new();
        let non_array_entry = non_array_tree.write(
            "main.vj",
            "func invalid(value: int) { for item in value {} }\n",
        );
        let non_array_graph = non_array_tree.graph(&non_array_entry);
        let mut non_array_analysis = crate::module_analysis::analyze_modules(
            &non_array_graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let Err(diagnostics) =
            crate::body_analysis::analyze_bodies(&non_array_graph, &mut non_array_analysis)
        else {
            panic!("a scalar was accepted as a for-in iterable");
        };
        assert!(
            diagnostics.iter().any(|diagnostic| {
                diagnostic.code == SemanticDiagnosticCode::UnsupportedTypeRule
            })
        );

        let mutation_tree = TempTree::new();
        let mutation_entry = mutation_tree.write(
            "main.vj",
            "func invalid(values: [int]) { for item in values { item = 1; } }\n",
        );
        let mutation_graph = mutation_tree.graph(&mutation_entry);
        let mut mutation_analysis = crate::module_analysis::analyze_modules(
            &mutation_graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let Err(diagnostics) =
            crate::body_analysis::analyze_bodies(&mutation_graph, &mut mutation_analysis)
        else {
            panic!("assignment to the immutable iteration binding was accepted");
        };
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == SemanticDiagnosticCode::TypeMismatch
                && diagnostic.message.contains("immutable for-in binding")
        }));
    }

    #[test]
    fn body_analysis_checks_calls_through_exported_import_bindings() {
        crate::isolate_test!(
            body_analysis_checks_calls_through_exported_import_bindings,
            __isolated_body_body_analysis_checks_calls_through_exported_import_bindings
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_body_analysis_checks_calls_through_exported_import_bindings() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import { add } from \"./math.vj\"\nfunc main() -> int { return add(1, 2); }\n",
        );
        tree.write(
            "math.vj",
            "export func add(left: int, right: int) -> int { return left + right; }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();

        crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap();
    }

    #[test]
    fn body_analysis_checks_calls_through_default_module_namespace_imports() {
        crate::isolate_test!(
            body_analysis_checks_calls_through_default_module_namespace_imports,
            __isolated_body_body_analysis_checks_calls_through_default_module_namespace_imports
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_body_analysis_checks_calls_through_default_module_namespace_imports() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import math from \"./math.vj\"\nfunc main() -> int { return math.add(1, 2); }\n",
        );
        tree.write(
            "math.vj",
            "export func add(left: int, right: int) -> int { return left + right; }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();

        crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap();
    }

    #[test]
    fn body_analysis_checks_equality_against_type_comparability() {
        crate::isolate_test!(
            body_analysis_checks_equality_against_type_comparability,
            __isolated_body_body_analysis_checks_equality_against_type_comparability
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_body_analysis_checks_equality_against_type_comparability() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "struct Pair { label: string }\nfunc same(left: Pair, right: Pair) -> bool { return left == right; }\nfunc sameOptional(left: Pair?, right: Pair?) -> bool { return left != right; }\nfunc samePointer(left: *int, right: *int) -> bool { return left === right; }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap();

        let entry = tree.write(
            "invalidEquality.vj",
            "struct HasArray { values: [int] }\nfunc sameArray(left: [int], right: [int]) -> bool { return left == right; }\nfunc sameStruct(left: HasArray, right: HasArray) -> bool { return left == right; }\nfunc identityOnInteger(left: int, right: int) -> bool { return left === right; }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let Err(diagnostics) = crate::body_analysis::analyze_bodies(&graph, &mut analysis) else {
            panic!("equality on dynamic arrays or identity on integers was accepted");
        };
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == SemanticDiagnosticCode::TypeMismatch
                && diagnostic.message.contains("equality is not defined")
        }));
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == SemanticDiagnosticCode::UnsupportedTypeRule
                && diagnostic.message.contains("identity comparison")
        }));
    }

    #[test]
    fn body_analysis_allows_optional_null_presence_checks_without_payload_equality() {
        crate::isolate_test!(body_analysis_allows_optional_null_presence_checks_without_payload_equality, __isolated_body_body_analysis_allows_optional_null_presence_checks_without_payload_equality);
    }

    #[allow(dead_code)]
    fn __isolated_body_body_analysis_allows_optional_null_presence_checks_without_payload_equality()
    {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "func isMissing(value: [[int]]?) -> bool { return value == null; }\nfunc isPresent(value: [[int]]?) -> bool { return null != value; }\nfunc compare(left: [[int]]?, right: [[int]]?) -> bool { return left == right; }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let Err(diagnostics) = crate::body_analysis::analyze_bodies(&graph, &mut analysis) else {
            panic!("equality between optional dynamic-array values was accepted");
        };
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == SemanticDiagnosticCode::TypeMismatch
                && diagnostic.message.contains("equality is not defined")
        }));

        let presence_entry = tree.write(
            "presence.vj",
            "func isMissing(value: [[int]]?) -> bool { return value == null; }\nfunc isPresent(value: [[int]]?) -> bool { return null != value; }\n",
        );
        let presence_graph = tree.graph(&presence_entry);
        let mut presence_analysis = crate::module_analysis::analyze_modules(
            &presence_graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        crate::body_analysis::analyze_bodies(&presence_graph, &mut presence_analysis).unwrap();
    }

    #[test]
    fn body_analysis_rejects_dynamic_indexing_without_a_runtime_rule() {
        crate::isolate_test!(
            body_analysis_rejects_dynamic_indexing_without_a_runtime_rule,
            __isolated_body_body_analysis_rejects_dynamic_indexing_without_a_runtime_rule
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_body_analysis_rejects_dynamic_indexing_without_a_runtime_rule() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "func indexAny(value: any) -> any { return value[0]; }\nfunc indexObject(value: object) -> any { return value[0]; }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let Err(diagnostics) = crate::body_analysis::analyze_bodies(&graph, &mut analysis) else {
            panic!("dynamic indexing without a selected runtime rule was accepted");
        };
        assert_eq!(
            diagnostics
                .iter()
                .filter(|diagnostic| {
                    diagnostic.code == SemanticDiagnosticCode::UnsupportedTypeRule
                        && diagnostic.message.contains("indexing this receiver type")
                })
                .count(),
            2
        );
    }

    #[test]
    fn any_does_not_make_array_elements_or_function_signatures_variant() {
        crate::isolate_test!(
            any_does_not_make_array_elements_or_function_signatures_variant,
            __isolated_body_any_does_not_make_array_elements_or_function_signatures_variant
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_any_does_not_make_array_elements_or_function_signatures_variant() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "func consume(values: [int]) -> void {}\nfunc callAny(value: (any) -> int, input: any) -> int { return value(input); }\nfunc passArray(values: [any]) -> void { consume(values); }\nfunc passFunction(value: (int) -> int, input: any) -> int { return callAny(value, input); }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let Err(diagnostics) = crate::body_analysis::analyze_bodies(&graph, &mut analysis) else {
            panic!("Any widened an array element type or function signature");
        };
        assert!(
            diagnostics
                .iter()
                .filter(|diagnostic| { diagnostic.code == SemanticDiagnosticCode::TypeMismatch })
                .count()
                >= 2
        );
    }

    #[test]
    fn namespace_member_calls_enforce_export_visibility_and_signature_types() {
        crate::isolate_test!(
            namespace_member_calls_enforce_export_visibility_and_signature_types,
            __isolated_body_namespace_member_calls_enforce_export_visibility_and_signature_types
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_namespace_member_calls_enforce_export_visibility_and_signature_types() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import math from \"./math.vj\"\nfunc main() -> int { return math.add(\"1\", 2); }\nfunc hidden() -> int { return math.privateValue(); }\n",
        );
        tree.write(
            "math.vj",
            "export func add(left: int, right: int) -> int { return left + right; }\nfunc privateValue() -> int { return 0; }\n",
        );
        let graph = tree.graph(&entry);

        let Err(diagnostics) = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        ) else {
            panic!("namespace access to a private declaration was accepted");
        };
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == SemanticDiagnosticCode::UnresolvedNamedImport
        }));

        let valid_entry = tree.write(
            "valid.vj",
            "import math from \"./math.vj\"\nfunc main() -> int { return math.add(\"1\", 2); }\n",
        );
        let valid_graph = tree.graph(&valid_entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &valid_graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let Err(diagnostics) = crate::body_analysis::analyze_bodies(&valid_graph, &mut analysis)
        else {
            panic!("namespace call with an invalid argument type was accepted");
        };
        assert!(
            diagnostics
                .iter()
                .any(|diagnostic| { diagnostic.code == SemanticDiagnosticCode::TypeMismatch })
        );

        let entry = tree.write(
            "uninitialized.vj",
            "var answer: int;\nfunc main() -> int { return 0; }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let Err(diagnostics) = crate::body_analysis::analyze_bodies(&graph, &mut analysis) else {
            panic!("module value without an initializer was accepted");
        };
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == SemanticDiagnosticCode::UnsupportedTypeRule
                && diagnostic.message.contains("without initializers")
        }));
    }

    #[test]
    fn explicit_module_values_are_type_checked_and_available_through_namespaces() {
        crate::isolate_test!(explicit_module_values_are_type_checked_and_available_through_namespaces, __isolated_body_explicit_module_values_are_type_checked_and_available_through_namespaces);
    }

    #[allow(dead_code)]
    fn __isolated_body_explicit_module_values_are_type_checked_and_available_through_namespaces() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import math from \"./math.vj\"\nfunc main() -> int { return math.answer; }\n",
        );
        tree.write("math.vj", "export const answer: int = 42;\n");
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();

        crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap();
    }

    #[test]
    fn constant_analysis_accepts_pure_dependencies_and_rejects_runtime_reads_and_cycles() {
        crate::isolate_test!(constant_analysis_accepts_pure_dependencies_and_rejects_runtime_reads_and_cycles, __isolated_body_constant_analysis_accepts_pure_dependencies_and_rejects_runtime_reads_and_cycles);
    }

    #[allow(dead_code)]
    fn __isolated_body_constant_analysis_accepts_pure_dependencies_and_rejects_runtime_reads_and_cycles()
     {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import { seed } from \"./values.vj\"\nconst answer: int = seed + 2\nconst ratio: float = 1.25 * 2.0\nconst enabled: bool = 2 < 3\nconst label: string = \"V\" + \"J\"\nconst minimum: int = -9223372036854775808\nfunc main() -> int { return answer; }\n",
        );
        tree.write("values.vj", "export const seed: int = 40\n");
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let checked = crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap();
        assert_eq!(
            checked.constants.get(&DeclarationId {
                module: graph.entry(),
                item_index: 1,
            }),
            Some(&crate::constant_analysis::ConstantValue::Int(42))
        );
        assert_eq!(
            checked.constants.get(&DeclarationId {
                module: graph.entry(),
                item_index: 2,
            }),
            Some(&crate::constant_analysis::ConstantValue::Float(
                2.5f64.to_bits()
            ))
        );
        assert_eq!(
            checked.constants.get(&DeclarationId {
                module: graph.entry(),
                item_index: 3,
            }),
            Some(&crate::constant_analysis::ConstantValue::Bool(true))
        );
        assert_eq!(
            checked.constants.get(&DeclarationId {
                module: graph.entry(),
                item_index: 4,
            }),
            Some(&crate::constant_analysis::ConstantValue::String(
                "VJ".to_owned()
            ))
        );
        assert_eq!(
            checked.constants.get(&DeclarationId {
                module: graph.entry(),
                item_index: 5,
            }),
            Some(&crate::constant_analysis::ConstantValue::Int(i64::MIN))
        );
        let imported_module = graph
            .modules()
            .iter()
            .find(|module| module.path.ends_with("values.vj"))
            .unwrap();
        assert_eq!(
            checked.constants.get(&DeclarationId {
                module: imported_module.id,
                item_index: 0,
            }),
            Some(&crate::constant_analysis::ConstantValue::Int(40))
        );

        let entry = tree.write(
            "call.vj",
            "func getValue() -> int { return 1; }\nconst answer: int = getValue()\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let diagnostics = crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap_err();
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == SemanticDiagnosticCode::UnsupportedTypeRule
                && diagnostic
                    .message
                    .contains("compile-time constant expression")
        }));

        let entry = tree.write(
            "localConstant.vj",
            "const seed: int = 20\nfunc main() -> int { const localSeed: int = seed; const answer: int = localSeed * 2 + 2; return answer; }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let checked = crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap();
        assert_eq!(
            checked.local_constants.get(&LocalBindingId {
                module: graph.entry(),
                ordinal: 0,
            }),
            Some(&crate::constant_analysis::ConstantValue::Int(20))
        );
        assert_eq!(
            checked.local_constants.get(&LocalBindingId {
                module: graph.entry(),
                ordinal: 1,
            }),
            Some(&crate::constant_analysis::ConstantValue::Int(42))
        );

        let entry = tree.write(
            "localCall.vj",
            "func getValue() -> int { return 1; }\nfunc main() -> int { const answer: int = getValue(); return answer; }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let diagnostics = crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap_err();
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == SemanticDiagnosticCode::UnsupportedTypeRule
                && diagnostic.message.contains("local constant initializer")
        }));

        let entry = tree.write(
            "localMutableRead.vj",
            "func main() -> int { let base: int = 1; const answer: int = base; return answer; }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let diagnostics = crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap_err();
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == SemanticDiagnosticCode::UnsupportedTypeRule
                && diagnostic.message.contains("local constant initializer")
        }));

        let entry = tree.write(
            "mutable.vj",
            "var base: int = 1\nconst answer: int = base\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let diagnostics = crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap_err();
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == SemanticDiagnosticCode::UnsupportedTypeRule
                && diagnostic
                    .message
                    .contains("compile-time constant expression")
        }));

        let entry = tree.write(
            "cycle.vj",
            "const first: int = second\nconst second: int = first\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let diagnostics = crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap_err();
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == SemanticDiagnosticCode::UnsupportedTypeRule
                && diagnostic.message.contains("constant dependency cycle")
        }));

        for (file, source) in [
            (
                "overflow.vj",
                "const answer: int = 9223372036854775807 + 1\n",
            ),
            ("divisionByZero.vj", "const answer: int = 1 / 0\n"),
        ] {
            let entry = tree.write(file, source);
            let graph = tree.graph(&entry);
            let mut analysis = crate::module_analysis::analyze_modules(
                &graph,
                &crate::semantic::PreludeSymbols::default(),
            )
            .unwrap();
            let diagnostics =
                crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap_err();
            assert!(diagnostics.iter().any(|diagnostic| {
                diagnostic.code == SemanticDiagnosticCode::UnsupportedTypeRule
                    && diagnostic.message.contains("cannot be evaluated safely")
            }));
        }
    }

    #[test]
    fn module_values_without_types_or_valid_initializers_fail_closed() {
        crate::isolate_test!(
            module_values_without_types_or_valid_initializers_fail_closed,
            __isolated_body_module_values_without_types_or_valid_initializers_fail_closed
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_module_values_without_types_or_valid_initializers_fail_closed() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "const answer = 42;\nfunc main() -> int { return 0; }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let Err(diagnostics) = crate::body_analysis::analyze_bodies(&graph, &mut analysis) else {
            panic!("untyped module value was accepted");
        };
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == SemanticDiagnosticCode::MissingModuleValueType
        }));

        let entry = tree.write(
            "invalid.vj",
            "const answer: int = \"forty two\";\nfunc main() -> int { return 0; }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let Err(diagnostics) = crate::body_analysis::analyze_bodies(&graph, &mut analysis) else {
            panic!("module initializer with the wrong type was accepted");
        };
        assert!(
            diagnostics
                .iter()
                .any(|diagnostic| { diagnostic.code == SemanticDiagnosticCode::TypeMismatch })
        );
    }

    #[test]
    fn body_analysis_type_checks_executable_top_level_statements() {
        crate::isolate_test!(
            body_analysis_type_checks_executable_top_level_statements,
            __isolated_body_body_analysis_type_checks_executable_top_level_statements
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_body_analysis_type_checks_executable_top_level_statements() {
        let tree = TempTree::new();
        let entry = tree.write("main.vj", "print(\"side effect\");\nfunc main() {}\n");
        let graph = tree.graph(&entry);
        let prelude = crate::semantic::PreludeSymbols::from_functions([(
            "print",
            crate::types::ExternalFunctionSignature {
                parameters: vec![crate::types::ExternalType::Builtin(BuiltinType::String)],
                result: crate::types::ExternalType::Builtin(BuiltinType::Void),
            },
        )])
        .unwrap();
        let mut analysis = crate::module_analysis::analyze_modules(&graph, &prelude).unwrap();
        crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap();

        let entry = tree.write("invalid.vj", "print(42);\nfunc main() {}\n");
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(&graph, &prelude).unwrap();
        let diagnostics = crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap_err();
        assert!(
            diagnostics
                .iter()
                .any(|diagnostic| { diagnostic.code == SemanticDiagnosticCode::TypeMismatch })
        );
    }

    #[test]
    fn body_analysis_checks_typed_prelude_calls_from_declarations() {
        crate::isolate_test!(
            body_analysis_checks_typed_prelude_calls_from_declarations,
            __isolated_body_body_analysis_checks_typed_prelude_calls_from_declarations
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_body_analysis_checks_typed_prelude_calls_from_declarations() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "func main() -> int { return add(20, 22); }\nfunc invalid() -> int { return add(\"20\", 22); }\n",
        );
        let graph = tree.graph(&entry);
        let prelude = crate::semantic::PreludeSymbols::from_functions([(
            "add",
            crate::types::ExternalFunctionSignature {
                parameters: vec![
                    crate::types::ExternalType::Builtin(crate::types::BuiltinType::Int),
                    crate::types::ExternalType::Builtin(crate::types::BuiltinType::Int),
                ],
                result: crate::types::ExternalType::Builtin(crate::types::BuiltinType::Int),
            },
        )])
        .unwrap();
        let mut analysis = crate::module_analysis::analyze_modules(&graph, &prelude).unwrap();

        let Err(diagnostics) = crate::body_analysis::analyze_bodies(&graph, &mut analysis) else {
            panic!("prelude call with an invalid argument type was accepted");
        };
        assert!(
            diagnostics
                .iter()
                .any(|diagnostic| { diagnostic.code == SemanticDiagnosticCode::TypeMismatch })
        );
    }

    #[test]
    fn prelude_declarations_reject_duplicate_callable_names() {
        crate::isolate_test!(
            prelude_declarations_reject_duplicate_callable_names,
            __isolated_body_prelude_declarations_reject_duplicate_callable_names
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_prelude_declarations_reject_duplicate_callable_names() {
        let function = crate::types::ExternalFunctionSignature {
            parameters: Vec::new(),
            result: crate::types::ExternalType::Builtin(crate::types::BuiltinType::Void),
        };
        let result = crate::semantic::PreludeSymbols::from_functions([
            ("duplicate", function.clone()),
            ("duplicate", function),
        ]);

        assert_eq!(result, Err(crate::semantic::PreludeError::DuplicateName));
    }

    #[test]
    fn prelude_values_without_callable_contracts_cannot_be_called() {
        crate::isolate_test!(
            prelude_values_without_callable_contracts_cannot_be_called,
            __isolated_body_prelude_values_without_callable_contracts_cannot_be_called
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_prelude_values_without_callable_contracts_cannot_be_called() {
        let tree = TempTree::new();
        let entry = tree.write("main.vj", "func main() -> void { placeholder(); }\n");
        let graph = tree.graph(&entry);
        let prelude = crate::semantic::PreludeSymbols::from_names(["placeholder"]);
        let mut analysis = crate::module_analysis::analyze_modules(&graph, &prelude).unwrap();

        let Err(diagnostics) = crate::body_analysis::analyze_bodies(&graph, &mut analysis) else {
            panic!("name-only prelude value was accepted as a callable");
        };
        assert!(
            diagnostics.iter().any(|diagnostic| {
                diagnostic.code == SemanticDiagnosticCode::UnsupportedTypeRule
            })
        );
    }

    #[test]
    fn body_analysis_rejects_bad_return_types_and_missing_returns() {
        crate::isolate_test!(
            body_analysis_rejects_bad_return_types_and_missing_returns,
            __isolated_body_body_analysis_rejects_bad_return_types_and_missing_returns
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_body_analysis_rejects_bad_return_types_and_missing_returns() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "func wrong() -> int { return \"text\"; }\nfunc partial(flag: bool) -> int { if flag { return 1; } }\nfunc truthy() -> int { if 1 { return 1; } else { return 0; } }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();

        let Err(diagnostics) = crate::body_analysis::analyze_bodies(&graph, &mut analysis) else {
            panic!("invalid return type and incomplete return paths were accepted");
        };

        assert!(
            diagnostics
                .iter()
                .any(|diagnostic| { diagnostic.code == SemanticDiagnosticCode::TypeMismatch })
        );
        assert!(
            diagnostics
                .iter()
                .any(|diagnostic| { diagnostic.code == SemanticDiagnosticCode::MissingReturn })
        );
    }

    #[test]
    fn body_analysis_tracks_loop_exits_and_nested_break_targets() {
        crate::isolate_test!(
            body_analysis_tracks_loop_exits_and_nested_break_targets,
            __isolated_body_body_analysis_tracks_loop_exits_and_nested_break_targets
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_body_analysis_tracks_loop_exits_and_nested_break_targets() {
        let tree = TempTree::new();
        let entry = tree.write(
            "infinite.vj",
            "func spin() -> int { while true {} }\nfunc continueLoop() -> int { while true { continue; } }\nfunc nested() -> int { while true { while true { break; } } }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap();

        let entry = tree.write(
            "breakExit.vj",
            "func mayBreak(flag: bool) -> int { while true { if flag { break; } else { return 1; } } }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let Err(diagnostics) = crate::body_analysis::analyze_bodies(&graph, &mut analysis) else {
            panic!("an infinite loop's reachable break path was ignored");
        };
        assert!(
            diagnostics
                .iter()
                .any(|diagnostic| { diagnostic.code == SemanticDiagnosticCode::MissingReturn })
        );
    }

    #[test]
    fn body_analysis_tracks_definite_initialization_across_branches() {
        crate::isolate_test!(
            body_analysis_tracks_definite_initialization_across_branches,
            __isolated_body_body_analysis_tracks_definite_initialization_across_branches
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_body_analysis_tracks_definite_initialization_across_branches() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "func initialized(flag: bool) -> int { let answer: int; if flag { answer = 1; } else { answer = 2; } return answer; }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap();

        let entry = tree.write(
            "maybeUninitialized.vj",
            "func maybe(flag: bool) -> int { let answer: int; if flag { answer = 1; } return answer; }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let Err(diagnostics) = crate::body_analysis::analyze_bodies(&graph, &mut analysis) else {
            panic!("a value initialized on only one branch was accepted after the branch");
        };
        assert!(
            diagnostics.iter().any(|diagnostic| {
                diagnostic.code == SemanticDiagnosticCode::UninitializedBinding
            })
        );
    }

    #[test]
    fn immutable_binding_can_be_initialized_once_but_not_reassigned() {
        crate::isolate_test!(
            immutable_binding_can_be_initialized_once_but_not_reassigned,
            __isolated_body_immutable_binding_can_be_initialized_once_but_not_reassigned
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_immutable_binding_can_be_initialized_once_but_not_reassigned() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "func invalid() -> int { let answer: int; answer = 1; answer = 2; return answer; }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let Err(diagnostics) = crate::body_analysis::analyze_bodies(&graph, &mut analysis) else {
            panic!("an immutable binding was assigned twice");
        };
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == SemanticDiagnosticCode::TypeMismatch
                && diagnostic.message.contains("already initialized")
        }));

        let entry = tree.write(
            "loopAssignment.vj",
            "func invalid(flag: bool) -> void { let answer: int; while flag { answer = 1; } }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let Err(diagnostics) = crate::body_analysis::analyze_bodies(&graph, &mut analysis) else {
            panic!("a repeated immutable assignment inside a loop was accepted");
        };
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == SemanticDiagnosticCode::UnsupportedTypeRule
                && diagnostic.message.contains("inside a loop")
        }));

        let entry = tree.write(
            "branchReassignment.vj",
            "func invalid(flag: bool) -> int { let answer: int; if flag { answer = 1; } answer = 2; return answer; }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        let Err(diagnostics) = crate::body_analysis::analyze_bodies(&graph, &mut analysis) else {
            panic!("a potentially repeated immutable assignment was accepted");
        };
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == SemanticDiagnosticCode::TypeMismatch
                && diagnostic.message.contains("already initialized")
        }));
    }

    #[test]
    fn body_analysis_does_not_turn_unsupported_dynamic_ops_or_invalid_break_into_success() {
        crate::isolate_test!(body_analysis_does_not_turn_unsupported_dynamic_ops_or_invalid_break_into_success, __isolated_body_body_analysis_does_not_turn_unsupported_dynamic_ops_or_invalid_break_into_success);
    }

    #[allow(dead_code)]
    fn __isolated_body_body_analysis_does_not_turn_unsupported_dynamic_ops_or_invalid_break_into_success()
     {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "func dynamic(value: any) -> any { return value + 1; }\nfunc bad() -> int { break; }\nasync func pending() -> int { return 1; }\n",
        );
        let graph = tree.graph(&entry);
        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();

        let Err(diagnostics) = crate::body_analysis::analyze_bodies(&graph, &mut analysis) else {
            panic!("unsupported dynamic operation or invalid break was accepted");
        };

        assert!(
            diagnostics.iter().any(|diagnostic| {
                diagnostic.code == SemanticDiagnosticCode::UnsupportedTypeRule
            })
        );
        assert!(
            diagnostics.iter().any(|diagnostic| {
                diagnostic.code == SemanticDiagnosticCode::InvalidControlFlow
            })
        );
    }

    #[test]
    fn module_analysis_rejects_unresolved_values_before_publishing() {
        crate::isolate_test!(
            module_analysis_rejects_unresolved_values_before_publishing,
            __isolated_body_module_analysis_rejects_unresolved_values_before_publishing
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_module_analysis_rejects_unresolved_values_before_publishing() {
        let tree = TempTree::new();
        let entry = tree.write("main.vj", "func unused() -> void { missingValue; }\n");
        let graph = tree.graph(&entry);

        let Err(diagnostics) = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        ) else {
            panic!("module with an unresolved value was published");
        };

        assert!(
            diagnostics.iter().any(|diagnostic| {
                diagnostic.code == SemanticDiagnosticCode::UnresolvedValueName
            })
        );
    }
}
