//! Source-spanned syntax tree and recursive-descent parser for VJ source.
//!
//! Nodes refer to the immutable source owned by the compilation session. The
//! parser rejects unsupported grammar instead of skipping tokens.

use crate::diagnostics::ParseError;
use crate::lexer::{self, NumberKind, Token, TokenKind};
use serde::{Deserialize, Serialize};
use std::sync::Arc;

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct ImportDecl {
    pub exported: bool,
    pub specifier: String,
    pub byte_offset: usize,
    pub bindings: Vec<ImportBinding>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct ImportBinding {
    pub kind: ImportBindingKind,
    pub local_name: String,
    pub byte_offset: usize,
    pub local_byte_offset: usize,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub enum ImportBindingKind {
    Default,
    Named(String),
    Namespace,
}

#[derive(Clone, Copy, Debug, Eq, Hash, PartialEq, Serialize, Deserialize)]
pub struct Span {
    pub start: usize,
    pub end: usize,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct Name {
    pub span: Span,
}

impl Name {
    fn text<'source>(&self, source: &'source str) -> &'source str {
        &source[self.span.start..self.span.end]
    }
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct ImportSyntax {
    pub specifier: String,
    pub byte_offset: usize,
    pub bindings: Vec<ImportBindingSyntax>,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct ImportBindingSyntax {
    pub kind: ImportBindingKindSyntax,
    pub local_name: Name,
    pub byte_offset: usize,
    pub local_byte_offset: usize,
}

#[derive(Clone, Copy, Debug, PartialEq, Serialize, Deserialize)]
pub enum ImportBindingKindSyntax {
    Default,
    Named(Name),
    Namespace,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct Module {
    pub source: Arc<str>,
    pub items: Vec<Item>,
    pub span: Span,
}

impl Module {
    pub fn name_text(&self, name: Name) -> &str {
        name.text(&self.source)
    }

    pub fn span_text(&self, span: Span) -> &str {
        &self.source[span.start..span.end]
    }
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct Item {
    pub exported: bool,
    pub kind: ItemKind,
    pub span: Span,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub enum ItemKind {
    Import(ImportSyntax),
    Function(Function),
    Variable(Variable),
    Struct(StructDecl),
    Enum(EnumDecl),
    Interface(InterfaceDecl),
    Impl(ImplDecl),
    TypeAlias(TypeAlias),
    TopLevel(Stmt),
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct Function {
    pub asynchronous: bool,
    pub name: Name,
    pub type_parameters: Vec<Name>,
    pub parameters: Vec<Parameter>,
    pub return_type: Option<Type>,
    pub body: Block,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct Parameter {
    pub name: Name,
    pub mutable: bool,
    pub variadic: bool,
    pub ty: Option<Type>,
    pub default: Option<Expr>,
    pub span: Span,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct Variable {
    pub name: Name,
    pub kind: VariableKind,
    pub ty: Option<Type>,
    pub initializer: Option<Expr>,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub enum VariableKind {
    Constant,
    Immutable,
    Mutable,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct StructDecl {
    pub name: Name,
    pub type_parameters: Vec<Name>,
    pub fields: Vec<Parameter>,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct ImplDecl {
    pub type_parameters: Vec<Name>,
    pub interface_type: Option<Type>,
    pub target_type: Type,
    pub methods: Vec<Function>,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct InterfaceDecl {
    pub name: Name,
    pub methods: Vec<InterfaceMethod>,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct InterfaceMethod {
    pub name: Name,
    pub parameters: Vec<Parameter>,
    pub return_type: Option<Type>,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct EnumDecl {
    pub name: Name,
    pub type_parameters: Vec<Name>,
    pub variants: Vec<EnumVariant>,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct EnumVariant {
    pub name: Name,
    pub payload: Vec<Type>,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct TypeAlias {
    pub name: Name,
    pub type_parameters: Vec<Name>,
    pub ty: Type,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct Type {
    pub kind: TypeKind,
    pub span: Span,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub enum TypeKind {
    Name(TypePath),
    Apply {
        constructor: TypePath,
        arguments: Vec<Type>,
    },
    Array(Box<Type>),
    Pointer(Box<Type>),
    Optional(Box<Type>),
    Union(Vec<Type>),
    Function {
        parameters: Vec<Type>,
        result: Box<Type>,
    },
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub enum TypePath {
    Single(Name),
    Qualified(Vec<Name>),
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct Block {
    pub statements: Vec<Stmt>,
    pub span: Span,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct Stmt {
    pub kind: StmtKind,
    pub span: Span,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub enum StmtKind {
    Block(Block),
    Variable(Variable),
    Expression(Expr),
    If {
        #[serde(default)]
        binding: Option<Name>,
        condition: Expr,
        then_branch: Block,
        else_branch: Option<Box<Stmt>>,
    },
    While {
        condition: Expr,
        body: Block,
    },
    For {
        initializer: Option<Box<Stmt>>,
        condition: Option<Expr>,
        update: Option<Expr>,
        body: Block,
    },
    ForEach {
        binding: Name,
        iterable: Expr,
        body: Block,
    },
    Match {
        value: Expr,
        arms: Vec<MatchArm>,
    },
    Return(Option<Expr>),
    Break,
    Continue,
    Throw(Expr),
    Try {
        body: Block,
        catches: Vec<CatchClause>,
    },
    Defer(Block),
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct CatchClause {
    pub name: Option<Name>,
    pub ty: Option<Type>,
    pub body: Block,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct MatchArm<T = Block> {
    pub pattern: MatchPattern,
    pub body: T,
    pub span: Span,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub enum MatchPattern {
    Wildcard(Span),
    EnumVariant {
        enum_path: TypePath,
        variant: Name,
        payload: Vec<Option<Name>>,
    },
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct Expr {
    pub kind: ExprKind,
    pub span: Span,
}

impl Expr {
    pub(crate) fn range_bounds(&self) -> Option<(&Expr, &Expr, bool)> {
        match &self.kind {
            ExprKind::Group(value) => value.range_bounds(),
            ExprKind::Binary { operator, left, right } if matches!(operator.as_str(), ".." | "..=") => {
                Some((left, right, operator == "..="))
            }
            _ => None,
        }
    }
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub enum ExprKind {
    Name(Name),
    Group(Box<Expr>),
    Number {
        kind: NumberLiteralKind,
        source: String,
    },
    String(String),
    Template(Vec<TemplatePart>),
    Bool(bool),
    Null,
    Undefined,
    Array(Vec<Expr>),
    Object(Vec<(PropertyName, Expr)>),
    Function(FunctionExpr),
    Lambda {
        asynchronous: bool,
        parameters: Vec<Parameter>,
        body: LambdaBody,
    },
    Unary {
        operator: String,
        operand: Box<Expr>,
        prefix: bool,
    },
    Binary {
        operator: String,
        left: Box<Expr>,
        right: Box<Expr>,
    },
    Assign {
        operator: String,
        target: Box<Expr>,
        value: Box<Expr>,
    },
    Call {
        callee: Box<Expr>,
        arguments: Vec<Expr>,
    },
    Member {
        receiver: Box<Expr>,
        name: Name,
        optional: bool,
        scoped: bool,
    },
    Index {
        receiver: Box<Expr>,
        index: Box<Expr>,
    },
    StructInit {
        name: Name,
        fields: Vec<(Name, Expr)>,
    },
    Cast {
        value: Box<Expr>,
        ty: Type,
    },
    Await(Box<Expr>),
    Match {
        value: Box<Expr>,
        arms: Vec<MatchArm<Expr>>,
    },
    Conditional {
        condition: Box<Expr>,
        then_value: Box<Expr>,
        else_value: Box<Expr>,
    },
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub enum TemplatePart {
    Text(Span),
    Expression(Expr),
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub enum PropertyName {
    Identifier(Name),
    String(String),
}

#[derive(Clone, Copy, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub enum NumberLiteralKind {
    Integer,
    Float,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct FunctionExpr {
    pub parameters: Vec<Parameter>,
    pub return_type: Option<Type>,
    pub body: Block,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub enum LambdaBody {
    Block(Block),
    Expression(Box<Expr>),
}

pub(crate) fn parse_expression(source: &str) -> Result<Expr, Vec<ParseError>> {
    let tokens = lexer::tokenize(source).map_err(|error| vec![error])?;
    let mut parser = Parser {
        source,
        tokens,
        index: 0,
        limit: source.len(),
        spellings: None,
    };
    let expression = parser.expression(0)?;
    if !parser.eof() {
        return parser.fail("expected end of expression");
    }
    Ok(expression)
}

pub fn parse_module(source: &str) -> Result<Module, Vec<ParseError>> {
    parse_shared_module(Arc::from(source))
}

pub fn parse_shared_module(source: Arc<str>) -> Result<Module, Vec<ParseError>> {
    parse_with_spellings(source, None)
}

pub(crate) fn parse_with_spellings(
    source: Arc<str>,
    spellings: Option<&std::cell::RefCell<Vec<Span>>>,
) -> Result<Module, Vec<ParseError>> {
    let tokens = lexer::tokenize(&source).map_err(|error| vec![error])?;
    Parser {
        source: &source,
        tokens,
        index: 0,
        limit: source.len(),
        spellings,
    }
    .module(Arc::clone(&source))
}

pub fn imports(module: &Module) -> Vec<ImportDecl> {
    module
        .items
        .iter()
        .filter_map(|item| match &item.kind {
            ItemKind::Import(import) => Some(ImportDecl {
                exported: item.exported,
                specifier: import.specifier.clone(),
                byte_offset: import.byte_offset,
                bindings: import
                    .bindings
                    .iter()
                    .map(|binding| ImportBinding {
                        kind: match binding.kind {
                            ImportBindingKindSyntax::Default => ImportBindingKind::Default,
                            ImportBindingKindSyntax::Named(imported) => {
                                ImportBindingKind::Named(imported.text(&module.source).to_owned())
                            }
                            ImportBindingKindSyntax::Namespace => ImportBindingKind::Namespace,
                        },
                        local_name: binding.local_name.text(&module.source).to_owned(),
                        byte_offset: binding.byte_offset,
                        local_byte_offset: binding.local_byte_offset,
                    })
                    .collect(),
            }),
            _ => None,
        })
        .collect()
}

struct Parser<'a> {
    source: &'a str,
    tokens: Vec<Token>,
    index: usize,
    limit: usize,
    spellings: Option<&'a std::cell::RefCell<Vec<Span>>>,
}

impl Parser<'_> {
    fn spelling(&self, start: usize, end: usize) -> Span {
        let span = Span { start, end };
        if let Some(spellings) = self.spellings {
            spellings.borrow_mut().push(span);
        }
        span
    }

    fn module(mut self, source: Arc<str>) -> Result<Module, Vec<ParseError>> {
        let start = 0;
        let mut items = Vec::new();
        while !self.eof() {
            let item = self.item()?;
            items.push(item);
        }
        Ok(Module {
            source,
            items,
            span: Span {
                start,
                end: self.source.len(),
            },
        })
    }

    fn item(&mut self) -> Result<Item, Vec<ParseError>> {
        let start = self.position();
        let exported = self.eat_word("export");
        let asynchronous = self.eat_word("async");
        let kind = if exported && self.peek_punct('{') {
            // Re-export syntax follows the established module contract used
            // by the C++ product parser: `export { name as alias } from
            // "module"`. Represent it as an exported import so the semantic
            // pass can resolve the source declaration before publishing it.
            let bindings = self.import_named_bindings()?;
            self.expect_word("from")?;
            let token = self
                .bump_if(TokenKind::StringLiteral)
                .ok_or_else(|| self.error("expected quoted re-export path"))?;
            let specifier =
                decode_string(token.text(self.source), token.start).map_err(|error| vec![error])?;
            self.terminator()?;
            ItemKind::Import(ImportSyntax {
                specifier,
                byte_offset: start,
                bindings,
            })
        } else if self.eat_word("import") {
            if self.peek_punct('(') {
                if exported || asynchronous {
                    return self.fail("dynamic import cannot be exported or async-qualified");
                }
                self.index -= 1;
                return Ok(Item {
                    exported: false,
                    kind: ItemKind::TopLevel(self.statement()?),
                    span: Span {
                        start,
                        end: self.previous_end(),
                    },
                });
            }
            if asynchronous {
                return self.fail("async cannot modify an import");
            }
            ItemKind::Import(self.import(start)?)
        } else if self.eat_word("func") {
            ItemKind::Function(self.function(start, asynchronous)?)
        } else if self.eat_word("struct") {
            if asynchronous {
                return self.fail("async cannot modify a struct");
            }
            ItemKind::Struct(self.struct_decl()?)
        } else if self.eat_word("enum") {
            if asynchronous {
                return self.fail("async cannot modify an enum");
            }
            ItemKind::Enum(self.enum_decl()?)
        } else if self.eat_word("interface") {
            if asynchronous {
                return self.fail("async cannot modify an interface");
            }
            ItemKind::Interface(self.interface_decl()?)
        } else if self.eat_word("impl") {
            if asynchronous {
                return self.fail("async cannot modify an impl block");
            }
            ItemKind::Impl(self.impl_decl()?)
        } else if self.eat_word("type") {
            if asynchronous {
                return self.fail("async cannot modify a type alias");
            }
            ItemKind::TypeAlias(self.type_alias()?)
        } else if asynchronous {
            return self.fail("expected func after async");
        } else if self.word("let") || self.word("const") || self.word("mut") || self.word("var") {
            ItemKind::Variable(self.variable()?)
        } else {
            if exported {
                return self.fail("export must precede a declaration");
            }
            self.index = self.index.saturating_sub(usize::from(asynchronous));
            return Ok(Item {
                exported,
                kind: ItemKind::TopLevel(self.statement()?),
                span: Span {
                    start,
                    end: self.previous_end(),
                },
            });
        };
        self.eat_punct(';');
        Ok(Item {
            exported,
            kind,
            span: Span {
                start,
                end: self.previous_end(),
            },
        })
    }

    fn import(&mut self, start: usize) -> Result<ImportSyntax, Vec<ParseError>> {
        let bindings = if self.peek_punct('{') {
            self.import_named_bindings()?
        } else if self.eat_operator("*") {
            let mut bindings = Vec::new();
            self.expect_word("as")?;
            let (name, at) = self.identifier("expected namespace binding")?;
            bindings.push(ImportBindingSyntax {
                kind: ImportBindingKindSyntax::Namespace,
                local_name: name,
                byte_offset: at,
                local_byte_offset: name.span.start,
            });
            bindings
        } else {
            let mut bindings = Vec::new();
            let (name, at) = self.identifier("expected import binding")?;
            bindings.push(ImportBindingSyntax {
                kind: ImportBindingKindSyntax::Default,
                local_name: name,
                byte_offset: at,
                local_byte_offset: name.span.start,
            });
            if self.eat_punct(',') {
                self.expect_punct('{')?;
                while !self.eat_punct('}') {
                    let (imported, at) = self.identifier("expected imported name or }")?;
                    let local = if self.eat_word("as") {
                        self.identifier("expected local name after as")?.0
                    } else {
                        imported
                    };
                    bindings.push(ImportBindingSyntax {
                        kind: ImportBindingKindSyntax::Named(imported),
                        local_name: local,
                        byte_offset: at,
                        local_byte_offset: local.span.start,
                    });
                    if self.eat_punct(',') {
                        continue;
                    }
                    self.expect_punct('}')?;
                    break;
                }
            }
            bindings
        };
        self.expect_word("from")?;
        let token = self
            .bump_if(TokenKind::StringLiteral)
            .ok_or_else(|| self.error("expected quoted import path"))?;
        let specifier =
            decode_string(token.text(self.source), token.start).map_err(|error| vec![error])?;
        self.terminator()?;
        Ok(ImportSyntax {
            specifier,
            byte_offset: start,
            bindings,
        })
    }

    fn import_named_bindings(&mut self) -> Result<Vec<ImportBindingSyntax>, Vec<ParseError>> {
        let mut bindings = Vec::new();
        self.expect_punct('{')?;
        while !self.eat_punct('}') {
            let (imported, at) = self.identifier("expected imported name or }")?;
            let local = if self.eat_word("as") {
                self.identifier("expected local name after as")?.0
            } else {
                imported
            };
            bindings.push(ImportBindingSyntax {
                kind: ImportBindingKindSyntax::Named(imported),
                local_name: local,
                byte_offset: at,
                local_byte_offset: local.span.start,
            });
            if self.eat_punct(',') {
                continue;
            }
            self.expect_punct('}')?;
            break;
        }
        Ok(bindings)
    }

    fn function(&mut self, _start: usize, asynchronous: bool) -> Result<Function, Vec<ParseError>> {
        let name = self.identifier("expected function name")?.0;
        let type_parameters = self.type_parameters()?;
        let parameters = self.parameters()?;
        let return_type = if self.eat_operator("->") {
            Some(self.ty()?)
        } else {
            None
        };
        let body = self.block()?;
        Ok(Function {
            asynchronous,
            name,
            type_parameters,
            parameters,
            return_type,
            body,
        })
    }

    fn parameters(&mut self) -> Result<Vec<Parameter>, Vec<ParseError>> {
        self.expect_punct('(')?;
        let mut parameters = Vec::new();
        while !self.eat_punct(')') {
            let start = self.position();
            let variadic = self.eat_operator("...");
            let mutable = self.eat_word("mut") || self.eat_word("let");
            let (name, _) = self.identifier("expected parameter name")?;
            let ty = if self.eat_punct(':') {
                Some(self.ty()?)
            } else {
                None
            };
            let suffix_variadic = self.eat_operator("...");
            if variadic && suffix_variadic {
                return self.fail("parameter has more than one variadic marker");
            }
            let default = if self.eat_operator("=") {
                Some(self.expression(0)?)
            } else {
                None
            };
            parameters.push(Parameter {
                name,
                mutable,
                variadic: variadic || suffix_variadic,
                ty,
                default,
                span: Span {
                    start,
                    end: self.previous_end(),
                },
            });
            if self.eat_punct(',') {
                continue;
            }
            self.expect_punct(')')?;
            break;
        }
        Ok(parameters)
    }

    fn variable(&mut self) -> Result<Variable, Vec<ParseError>> {
        let kind = if self.eat_word("const") {
            VariableKind::Constant
        } else if self.eat_word("mut") || self.eat_word("var") {
            VariableKind::Mutable
        } else if self.eat_word("let") {
            if self.eat_word("mut") {
                VariableKind::Mutable
            } else {
                VariableKind::Immutable
            }
        } else {
            return self.fail("expected a variable declaration");
        };
        let name = self.identifier("expected variable name")?.0;
        let ty = if self.eat_punct(':') {
            Some(self.ty()?)
        } else {
            None
        };
        let initializer = if self.eat_operator("=") {
            Some(self.expression(0)?)
        } else {
            None
        };
        if initializer.is_none() && ty.is_none() {
            return self.fail("variable requires a type or initializer");
        }
        self.terminator()?;
        Ok(Variable {
            name,
            kind,
            ty,
            initializer,
        })
    }

    fn struct_decl(&mut self) -> Result<StructDecl, Vec<ParseError>> {
        let name = self.identifier("expected struct name")?.0;
        let type_parameters = self.type_parameters()?;
        self.expect_punct('{')?;
        let mut fields = Vec::new();
        while !self.eat_punct('}') {
            let start = self.position();
            let (name, _) = self.identifier("expected field name")?;
            self.expect_punct(':')?;
            let ty = Some(self.ty()?);
            let default = if self.eat_operator("=") {
                Some(self.expression(0)?)
            } else {
                None
            };
            fields.push(Parameter {
                name,
                mutable: false,
                variadic: false,
                ty,
                default,
                span: Span {
                    start,
                    end: self.previous_end(),
                },
            });
            if self.eat_punct(',') || self.eat_punct(';') || self.line_break_before_current() {
                continue;
            }
            self.expect_punct('}')?;
            break;
        }
        Ok(StructDecl {
            name,
            type_parameters,
            fields,
        })
    }

    fn enum_decl(&mut self) -> Result<EnumDecl, Vec<ParseError>> {
        let name = self.identifier("expected enum name")?.0;
        let type_parameters = self.type_parameters()?;
        self.expect_punct('{')?;
        let mut variants = Vec::new();
        while !self.eat_punct('}') {
            let (variant, _) = self.identifier("expected enum variant")?;
            let mut payload = Vec::new();
            if self.eat_punct('(') {
                while !self.eat_punct(')') {
                    payload.push(self.ty()?);
                    if self.eat_punct(',') {
                        continue;
                    }
                    self.expect_punct(')')?;
                    break;
                }
            }
            variants.push(EnumVariant {
                name: variant,
                payload,
            });
            if self.eat_punct(',') || self.eat_punct(';') || self.line_break_before_current() {
                continue;
            }
            self.expect_punct('}')?;
            break;
        }
        Ok(EnumDecl {
            name,
            type_parameters,
            variants,
        })
    }

    fn impl_decl(&mut self) -> Result<ImplDecl, Vec<ParseError>> {
        let type_parameters = self.type_parameters()?;
        let first_type = self.ty()?;
        let (interface_type, target_type) = if self.eat_word("for") {
            (Some(first_type), self.ty()?)
        } else {
            (None, first_type)
        };
        self.expect_punct('{')?;
        let mut methods = Vec::new();
        while !self.eat_punct('}') {
            if self.eof() {
                return self.fail("expected '}' after impl methods");
            }
            // Newlines are retained as trivia on tokens, so the next method
            // can be read directly without advancing the token cursor.
            if self.eat_punct('}') {
                break;
            }
            let start = self.position();
            let asynchronous = self.eat_word("async");
            if !self.eat_word("func") {
                return self.fail("expected function declaration in impl block");
            }
            methods.push(self.function(start, asynchronous)?);
        }
        Ok(ImplDecl {
            type_parameters,
            interface_type,
            target_type,
            methods,
        })
    }

    fn interface_decl(&mut self) -> Result<InterfaceDecl, Vec<ParseError>> {
        let name = self.identifier("expected interface name")?.0;
        self.expect_punct('{')?;
        let mut methods = Vec::new();
        while !self.eat_punct('}') {
            if self.eof() {
                return self.fail("expected '}' after interface methods");
            }
            self.expect_word("func")?;
            let method_name = self.identifier("expected interface method name")?.0;
            let parameters = self.parameters()?;
            let return_type = if self.eat_operator("->") {
                Some(self.ty()?)
            } else {
                None
            };
            methods.push(InterfaceMethod {
                name: method_name,
                parameters,
                return_type,
            });
            if !self.eat_punct(';') && !self.line_break_before_current() && !self.peek_punct('}') {
                return self.fail("expected interface method terminator");
            }
        }
        Ok(InterfaceDecl { name, methods })
    }

    fn type_alias(&mut self) -> Result<TypeAlias, Vec<ParseError>> {
        let name = self.identifier("expected type name")?.0;
        let type_parameters = self.type_parameters()?;
        self.expect_operator("=")?;
        let ty = self.ty()?;
        self.terminator()?;
        Ok(TypeAlias {
            name,
            type_parameters,
            ty,
        })
    }

    fn type_parameters(&mut self) -> Result<Vec<Name>, Vec<ParseError>> {
        if !self.eat_operator("<") {
            return Ok(Vec::new());
        }
        let mut parameters = Vec::new();
        loop {
            parameters.push(self.identifier("expected type parameter")?.0);
            if self.eat_punct(',') {
                continue;
            }
            self.expect_operator(">")?;
            return Ok(parameters);
        }
    }

    fn ty(&mut self) -> Result<Type, Vec<ParseError>> {
        let start = self.position();
        let mut ty = if self.eat_operator("*") {
            TypeKind::Pointer(Box::new(self.ty()?))
        } else if self.eat_punct('[') {
            let inner = self.ty()?;
            self.expect_punct(']')?;
            TypeKind::Array(Box::new(inner))
        } else if self.eat_punct('(') {
            let mut params = Vec::new();
            while !self.eat_punct(')') {
                params.push(self.ty()?);
                if self.eat_punct(',') {
                    continue;
                }
                self.expect_punct(')')?;
                break;
            }
            if self.eat_operator("->") {
                TypeKind::Function {
                    parameters: params,
                    result: Box::new(self.ty()?),
                }
            } else if params.len() == 1 {
                return Ok(params.remove(0));
            } else {
                return self.fail("parenthesized type list requires ->");
            }
        } else if self.eat_word("func") {
            self.expect_punct('(')?;
            let mut parameters = Vec::new();
            while !self.eat_punct(')') {
                parameters.push(self.ty()?);
                if self.eat_punct(',') {
                    continue;
                }
                self.expect_punct(')')?;
                break;
            }
            self.expect_operator("->")?;
            TypeKind::Function {
                parameters,
                result: Box::new(self.ty()?),
            }
        } else {
            let (name, _) = self.identifier("expected type")?;
            let path = if self.eat_punct('.') {
                let mut names = vec![name];
                names.push(self.identifier("expected qualified type name")?.0);
                while self.eat_punct('.') {
                    names.push(self.identifier("expected qualified type name")?.0);
                }
                TypePath::Qualified(names)
            } else {
                TypePath::Single(name)
            };
            if self.eat_operator("<") {
                let mut arguments = Vec::new();
                loop {
                    arguments.push(self.ty()?);
                    if self.eat_punct(',') {
                        continue;
                    }
                    self.expect_operator(">")?;
                    break;
                }
                TypeKind::Apply {
                    constructor: path,
                    arguments,
                }
            } else {
                TypeKind::Name(path)
            }
        };
        if self.eat_punct('?') {
            ty = TypeKind::Optional(Box::new(Type {
                kind: ty,
                span: Span {
                    start,
                    end: self.previous_end(),
                },
            }));
        }
        if self.eat_operator("|") {
            let mut members = vec![Type {
                kind: ty,
                span: Span {
                    start,
                    end: self.previous_end(),
                },
            }];
            loop {
                members.push(self.ty()?);
                if !self.eat_operator("|") {
                    break;
                }
            }
            ty = TypeKind::Union(members);
        }
        Ok(Type {
            kind: ty,
            span: Span {
                start,
                end: self.previous_end(),
            },
        })
    }

    fn block(&mut self) -> Result<Block, Vec<ParseError>> {
        let start = self.position();
        self.expect_punct('{')?;
        let mut statements = Vec::new();
        while !self.eat_punct('}') {
            if self.eof() {
                return self.fail("unterminated block");
            }
            if !self.eat_punct(';') {
                statements.push(self.statement()?);
            }
        }
        Ok(Block {
            statements,
            span: Span {
                start,
                end: self.previous_end(),
            },
        })
    }

    fn statement(&mut self) -> Result<Stmt, Vec<ParseError>> {
        let start = self.position();
        let kind = if self.peek_punct('{') {
            StmtKind::Block(self.block()?)
        } else if self.word("let") || self.word("const") || self.word("mut") || self.word("var") {
            StmtKind::Variable(self.variable()?)
        } else if self.eat_word("if") {
            let binding_condition = self.peek_punct('(')
                && self.tokens.get(self.index + 1).is_some_and(|token| {
                    token.kind == TokenKind::Identifier && token.text(self.source) == "let"
                });
            let (binding, condition) = if binding_condition {
                self.expect_punct('(')?;
                self.expect_word("let")?;
                let (name, _) = self.identifier("expected conditional binding")?;
                self.expect_operator("=")?;
                let value = self.expression(0)?;
                self.expect_punct(')')?;
                (Some(name), value)
            } else {
                (None, self.condition()?)
            };
            let then_branch = self.block()?;
            let else_branch = if self.eat_word("else") {
                Some(Box::new(if self.word("if") {
                    self.statement()?
                } else {
                    Stmt {
                        kind: StmtKind::Block(self.block()?),
                        span: Span {
                            start: self.previous_end(),
                            end: self.previous_end(),
                        },
                    }
                }))
            } else {
                None
            };
            StmtKind::If {
                binding,
                condition,
                then_branch,
                else_branch,
            }
        } else if self.eat_word("while") {
            let condition = self.condition()?;
            StmtKind::While {
                condition,
                body: self.block()?,
            }
        } else if self.eat_word("for") {
            return self.for_statement(start);
        } else if self.eat_word("match") {
            let value = self.expression(0)?;
            let arms = self.match_arms(Self::block)?;
            StmtKind::Match { value, arms }
        } else if self.eat_word("return") {
            let value = if self.peek_punct(';')
                || self.line_break_before_current()
                || self.peek_punct('}')
                || self.eof()
            {
                None
            } else {
                Some(self.expression(0)?)
            };
            self.terminator()?;
            StmtKind::Return(value)
        } else if self.eat_word("break") {
            self.terminator()?;
            StmtKind::Break
        } else if self.eat_word("continue") {
            self.terminator()?;
            StmtKind::Continue
        } else if self.eat_word("throw") {
            let value = self.expression(0)?;
            self.terminator()?;
            StmtKind::Throw(value)
        } else if self.eat_word("try") {
            let body = self.block()?;
            let mut catches = Vec::new();
            self.expect_word("catch")?;
            loop {
                let (name, ty) = if self.eat_punct('(') {
                    let name = self.identifier("expected catch binding")?.0;
                    let ty = if self.eat_punct(':') { Some(self.ty()?) } else { None };
                    self.expect_punct(')')?;
                    (Some(name), ty)
                } else {
                    (None, None)
                };
                catches.push(CatchClause { name, ty, body: self.block()? });
                if !self.eat_word("catch") {
                    break;
                }
            }
            StmtKind::Try { body, catches }
        } else if self.eat_word("defer") {
            StmtKind::Defer(self.block()?)
        } else {
            let expression = self.expression(0)?;
            self.terminator()?;
            StmtKind::Expression(expression)
        };
        Ok(Stmt {
            kind,
            span: Span {
                start,
                end: self.previous_end(),
            },
        })
    }

    fn for_statement(&mut self, start: usize) -> Result<Stmt, Vec<ParseError>> {
        if !self.peek_punct('(') {
            let binding = self.identifier("expected for-loop binding")?.0;
            self.expect_word("in")?;
            let iterable = self.expression(0)?;
            let body = self.block()?;
            return Ok(Stmt {
                kind: StmtKind::ForEach {
                    binding,
                    iterable,
                    body,
                },
                span: Span {
                    start,
                    end: self.previous_end(),
                },
            });
        }
        self.expect_punct('(')?;
        let initializer = if self.eat_punct(';') {
            None
        } else if self.word("let") || self.word("mut") || self.word("const") {
            Some(Box::new(Stmt {
                kind: StmtKind::Variable(self.variable_no_semicolon()?),
                span: Span {
                    start: self.previous_end(),
                    end: self.previous_end(),
                },
            }))
        } else {
            let expr = self.expression(0)?;
            self.expect_punct(';')?;
            Some(Box::new(Stmt {
                kind: StmtKind::Expression(expr),
                span: Span {
                    start,
                    end: self.previous_end(),
                },
            }))
        };
        let condition = if self.eat_punct(';') {
            None
        } else {
            let expr = self.expression(0)?;
            self.expect_punct(';')?;
            Some(expr)
        };
        let update = if self.peek_punct(')') {
            None
        } else {
            Some(self.expression(0)?)
        };
        self.expect_punct(')')?;
        let body = self.block()?;
        Ok(Stmt {
            kind: StmtKind::For {
                initializer,
                condition,
                update,
                body,
            },
            span: Span {
                start,
                end: self.previous_end(),
            },
        })
    }

    fn match_pattern(&mut self) -> Result<MatchPattern, Vec<ParseError>> {
        if self.word("_") {
            let span = self.bump().unwrap();
            return Ok(MatchPattern::Wildcard(Span {
                start: span.start,
                end: span.end,
            }));
        }
        let (first, _) = self.identifier("expected enum variant pattern or `_`")?;
        let mut path = vec![first];
        while self.eat_punct('.') {
            path.push(self.identifier("expected qualified enum name")?.0);
        }
        self.expect_operator("::")?;
        let variant = self.identifier("expected enum variant name")?.0;
        let mut payload = Vec::new();
        if self.eat_punct('(') {
            while !self.eat_punct(')') {
                if self.eof() {
                    return self.fail("unterminated enum variant pattern");
                }
                if self.word("_") {
                    self.bump();
                    payload.push(None);
                } else {
                    payload.push(Some(self.identifier("expected payload binding or `_`")?.0));
                }
                if self.eat_punct(',') {
                    continue;
                }
                self.expect_punct(')')?;
                break;
            }
        }
        let enum_path = match path.as_slice() {
            [name] => TypePath::Single(*name),
            _ => TypePath::Qualified(path),
        };
        Ok(MatchPattern::EnumVariant {
            enum_path,
            variant,
            payload,
        })
    }

    fn variable_no_semicolon(&mut self) -> Result<Variable, Vec<ParseError>> {
        let variable = self.variable_inner()?;
        Ok(variable)
    }

    fn variable_inner(&mut self) -> Result<Variable, Vec<ParseError>> {
        let first = self.take_word();
        let kind = match first.as_deref() {
            Some("const") => VariableKind::Constant,
            Some("mut" | "var") => VariableKind::Mutable,
            Some("let") if self.eat_word("mut") => VariableKind::Mutable,
            Some("let") => VariableKind::Immutable,
            _ => return self.fail("expected a variable declaration"),
        };
        let name = self.identifier("expected variable name")?.0;
        let ty = if self.eat_punct(':') {
            Some(self.ty()?)
        } else {
            None
        };
        let initializer = if self.eat_operator("=") {
            Some(self.expression(0)?)
        } else {
            None
        };
        if initializer.is_none() && ty.is_none() {
            return self.fail("variable requires a type or initializer");
        }
        Ok(Variable {
            name,
            kind,
            ty,
            initializer,
        })
    }

    fn condition(&mut self) -> Result<Expr, Vec<ParseError>> {
        self.expression(0)
    }

    fn expression(&mut self, min_precedence: u8) -> Result<Expr, Vec<ParseError>> {
        let mut left = self.prefix()?;
        loop {
            if self.peek_punct('(') {
                let start = left.span.start;
                self.bump();
                let mut arguments = Vec::new();
                while !self.eat_punct(')') {
                    arguments.push(self.expression(0)?);
                    if self.eat_punct(',') {
                        continue;
                    }
                    self.expect_punct(')')?;
                    break;
                }
                left = Expr {
                    kind: ExprKind::Call {
                        callee: Box::new(left),
                        arguments,
                    },
                    span: Span {
                        start,
                        end: self.previous_end(),
                    },
                };
                continue;
            }
            if self.eat_punct('[') {
                let index = self.expression(0)?;
                self.expect_punct(']')?;
                let start = left.span.start;
                left = Expr {
                    kind: ExprKind::Index {
                        receiver: Box::new(left),
                        index: Box::new(index),
                    },
                    span: Span {
                        start,
                        end: self.previous_end(),
                    },
                };
                continue;
            }
            let optional = self.eat_operator("?.");
            let scoped = !optional && self.eat_operator("::");
            if optional || scoped || self.eat_punct('.') {
                let start = left.span.start;
                let (name, _) = self.identifier("expected member name")?;
                left = Expr {
                    kind: ExprKind::Member {
                        receiver: Box::new(left),
                        name,
                        optional,
                        scoped,
                    },
                    span: Span {
                        start,
                        end: self.previous_end(),
                    },
                };
                continue;
            }
            if self.eat_word("as") {
                if min_precedence > 7 {
                    self.index -= 1;
                    break;
                }
                let ty = self.ty()?;
                let start = left.span.start;
                left = Expr {
                    kind: ExprKind::Cast {
                        value: Box::new(left),
                        ty,
                    },
                    span: Span {
                        start,
                        end: self.previous_end(),
                    },
                };
                continue;
            }
            if self.peek_operator("++") || self.peek_operator("--") {
                let operator = self.bump().unwrap().text(self.source).to_owned();
                let start = left.span.start;
                let end = self.previous_end();
                left = Expr {
                    kind: ExprKind::Unary {
                        operator,
                        operand: Box::new(left),
                        prefix: false,
                    },
                    span: Span { start, end },
                };
                continue;
            }
            let Some((operator, precedence, right_associative, assignment)) =
                self.binary_operator()
            else {
                break;
            };
            if precedence < min_precedence {
                break;
            }
            self.bump();
            let right = self.expression(if right_associative {
                precedence
            } else {
                precedence + 1
            })?;
            let span = Span {
                start: left.span.start,
                end: right.span.end,
            };
            let kind = if assignment {
                ExprKind::Assign {
                    operator,
                    target: Box::new(left),
                    value: Box::new(right),
                }
            } else {
                ExprKind::Binary {
                    operator,
                    left: Box::new(left),
                    right: Box::new(right),
                }
            };
            left = Expr { kind, span };
        }
        if min_precedence == 0 && self.eat_punct('?') {
            let then_value = self.expression(0)?;
            self.expect_punct(':')?;
            let else_value = self.expression(0)?;
            let start = left.span.start;
            let end = else_value.span.end;
            left = Expr {
                kind: ExprKind::Conditional {
                    condition: Box::new(left),
                    then_value: Box::new(then_value),
                    else_value: Box::new(else_value),
                },
                span: Span { start, end },
            };
        }
        Ok(left)
    }

    fn match_arms<T>(
        &mut self,
        parse_body: impl Fn(&mut Self) -> Result<T, Vec<ParseError>>,
    ) -> Result<Vec<MatchArm<T>>, Vec<ParseError>> {
        self.expect_punct('{')?;
        let mut arms = Vec::new();
        while !self.eat_punct('}') {
            let start = self.position();
            let pattern = self.match_pattern()?;
            self.expect_operator("=>")?;
            let body = parse_body(self)?;
            arms.push(MatchArm {
                pattern,
                body,
                span: Span { start, end: self.previous_end() },
            });
            self.eat_punct(',');
        }
        Ok(arms)
    }

    fn prefix(&mut self) -> Result<Expr, Vec<ParseError>> {
        if self.eat_word("match") {
            let start = self.tokens[self.index - 1].start;
            let value = Box::new(self.expression(0)?);
            let arms = self.match_arms(|parser| parser.expression(0))?;
            return Ok(Expr {
                kind: ExprKind::Match { value, arms },
                span: Span { start, end: self.previous_end() },
            });
        }
        let start = self.position();
        let asynchronous = self.looks_like_async_lambda();
        if asynchronous {
            self.bump();
        }
        if self.looks_like_lambda() {
            self.expect_punct('(')?;
            let parameters = self.parameters_after_open_paren()?;
            self.expect_operator("=>")?;
            let body = if self.peek_punct('{') {
                LambdaBody::Block(self.block()?)
            } else {
                LambdaBody::Expression(Box::new(self.expression(0)?))
            };
            let end = match &body {
                LambdaBody::Block(block) => block.span.end,
                LambdaBody::Expression(expr) => expr.span.end,
            };
            return Ok(Expr {
                kind: ExprKind::Lambda {
                    asynchronous,
                    parameters,
                    body,
                },
                span: Span { start, end },
            });
        }
        if self.eat_word("await") {
            let operand = self.expression(12)?;
            return Ok(Expr {
                span: Span {
                    start,
                    end: operand.span.end,
                },
                kind: ExprKind::Await(Box::new(operand)),
            });
        }
        if self.peek_operator("!")
            || self.peek_operator("-")
            || self.peek_operator("+")
            || self.peek_operator("~")
            || self.peek_operator("++")
            || self.peek_operator("--")
        {
            let operator = self.bump().unwrap().text(self.source).to_owned();
            let operand = self.expression(12)?;
            return Ok(Expr {
                span: Span {
                    start,
                    end: operand.span.end,
                },
                kind: ExprKind::Unary {
                    operator,
                    operand: Box::new(operand),
                    prefix: true,
                },
            });
        }
        if self.eat_word("func") {
            let parameters = self.parameters()?;
            let return_type = if self.eat_operator("->") {
                Some(self.ty()?)
            } else {
                None
            };
            let body = self.block()?;
            return Ok(Expr {
                span: Span {
                    start,
                    end: body.span.end,
                },
                kind: ExprKind::Function(FunctionExpr {
                    parameters,
                    return_type,
                    body,
                }),
            });
        }
        let token = self
            .bump()
            .ok_or_else(|| self.error("expected expression"))?;
        let text = token.text(self.source);
        let kind = match token.kind {
            TokenKind::Identifier => match text {
                "true" => ExprKind::Bool(true),
                "false" => ExprKind::Bool(false),
                "null" => ExprKind::Null,
                "undefined" => ExprKind::Undefined,
                _ => ExprKind::Name(Name {
                    span: self.spelling(token.start, token.end),
                }),
            },
            TokenKind::Number(kind) => ExprKind::Number {
                kind: match kind {
                    NumberKind::Integer => NumberLiteralKind::Integer,
                    NumberKind::Float => NumberLiteralKind::Float,
                },
                source: text.to_owned(),
            },
            TokenKind::StringLiteral => {
                ExprKind::String(decode_string(text, token.start).map_err(|error| vec![error])?)
            }
            TokenKind::TemplateLiteral => ExprKind::Template(self.template_parts(token)?),
            TokenKind::Punctuation('(') => {
                let expr = self.expression(0)?;
                self.expect_punct(')')?;
                return Ok(Expr {
                    kind: ExprKind::Group(Box::new(expr)),
                    span: Span {
                        start: token.start,
                        end: self.previous_end(),
                    },
                });
            }
            TokenKind::Punctuation('[') => {
                let mut values = Vec::new();
                while !self.eat_punct(']') {
                    values.push(self.expression(0)?);
                    if self.eat_punct(',') {
                        continue;
                    }
                    self.expect_punct(']')?;
                    break;
                }
                ExprKind::Array(values)
            }
            TokenKind::Punctuation('{') => {
                let mut fields = Vec::new();
                while !self.eat_punct('}') {
                    let key = if let Some(key) = self.bump_if(TokenKind::StringLiteral) {
                        PropertyName::String(
                            decode_string(key.text(self.source), key.start)
                                .map_err(|error| vec![error])?,
                        )
                    } else {
                        PropertyName::Identifier(self.identifier("expected object field")?.0)
                    };
                    self.expect_punct(':')?;
                    fields.push((key, self.expression(0)?));
                    if self.eat_punct(',') {
                        continue;
                    }
                    self.expect_punct('}')?;
                    break;
                }
                ExprKind::Object(fields)
            }
            _ => return self.fail("token cannot begin an expression"),
        };
        let mut expression = Expr {
            kind,
            span: Span {
                start: token.start,
                end: token.end,
            },
        };
        if matches!(&expression.kind, ExprKind::Name(name) if name.text(self.source).chars().next().is_some_and(char::is_uppercase))
            && self.looks_like_struct_init()
        {
            let name = if let ExprKind::Name(name) = expression.kind {
                name
            } else {
                unreachable!()
            };
            self.bump();
            let mut fields = Vec::new();
            while !self.eat_punct('}') {
                let field = self.identifier("expected struct field")?.0;
                self.expect_punct(':')?;
                fields.push((field, self.expression(0)?));
                if self.eat_punct(',') {
                    continue;
                }
                self.expect_punct('}')?;
                break;
            }
            expression = Expr {
                kind: ExprKind::StructInit { name, fields },
                span: Span {
                    start,
                    end: self.previous_end(),
                },
            };
        }
        Ok(expression)
    }

    fn template_parts(&self, token: Token) -> Result<Vec<TemplatePart>, Vec<ParseError>> {
        let content_start = token.start + 1;
        let content_end = token.end.saturating_sub(1);
        let bytes = self.source.as_bytes();
        let mut parts = Vec::new();
        let mut cursor = content_start;
        let mut text_start = content_start;

        while cursor < content_end {
            if bytes[cursor] == b'\\' {
                cursor = (cursor + 2).min(content_end);
                continue;
            }
            if bytes[cursor] == b'$' && bytes.get(cursor + 1) == Some(&b'{') {
                if text_start < cursor {
                    decode_template_text(&self.source[text_start..cursor], text_start)
                        .map_err(|error| vec![error])?;
                    parts.push(TemplatePart::Text(self.spelling(text_start, cursor)));
                }
                let expression_end = lexer::template_interpolation_end(self.source, cursor)
                    .map_err(|error| vec![error])?;
                let closing_brace = expression_end - 1;
                if closing_brace > content_end {
                    return Err(vec![ParseError {
                        byte_offset: Some(cursor),
                        message: "template interpolation extends beyond its literal".to_owned(),
                    }]);
                }
                parts.push(TemplatePart::Expression(
                    self.template_expression(cursor + 2, closing_brace)?,
                ));
                cursor = expression_end;
                text_start = cursor;
                continue;
            }
            cursor += 1;
        }
        if text_start < content_end {
            decode_template_text(&self.source[text_start..content_end], text_start)
                .map_err(|error| vec![error])?;
            parts.push(TemplatePart::Text(self.spelling(text_start, content_end)));
        }
        Ok(parts)
    }

    fn template_expression(&self, start: usize, end: usize) -> Result<Expr, Vec<ParseError>> {
        let fragment = &self.source[start..end];
        let mut tokens = lexer::tokenize(fragment).map_err(|mut error| {
            error.byte_offset = error.byte_offset.map(|offset| offset + start);
            vec![error]
        })?;
        for token in &mut tokens {
            token.start += start;
            token.end += start;
        }
        let mut parser = Parser {
            source: self.source,
            tokens,
            index: 0,
            limit: end,
            spellings: self.spellings,
        };
        let expression = parser.expression(0)?;
        if !parser.eof() {
            return parser.fail("unexpected token after template interpolation expression");
        }
        Ok(expression)
    }

    fn binary_operator(&self) -> Option<(String, u8, bool, bool)> {
        let text = self.current()?.text(self.source);
        let (precedence, right, assign) = match text {
            "=" | "+=" | "-=" | "*=" | "/=" | "%=" => (1, true, true),
            "??" => (2, true, false),
            "||" => (3, false, false),
            "&&" => (4, false, false),
            "==" | "!=" | "===" | "!==" => (5, false, false),
            "<" | ">" | "<=" | ">=" => (6, false, false),
            ".." | "..=" => (7, false, false),
            "+" | "-" => (8, false, false),
            "*" | "/" | "%" => (9, false, false),
            "**" => (10, true, false),
            _ => return None,
        };
        Some((text.to_owned(), precedence, right, assign))
    }

    fn parameters_after_open_paren(&mut self) -> Result<Vec<Parameter>, Vec<ParseError>> {
        let mut parameters = Vec::new();
        while !self.eat_punct(')') {
            let start = self.position();
            let variadic = self.eat_operator("...");
            let mutable = self.eat_word("mut") || self.eat_word("let");
            let (name, _) = self.identifier("expected lambda parameter")?;
            let ty = if self.eat_punct(':') {
                Some(self.ty()?)
            } else {
                None
            };
            let default = if self.eat_operator("=") {
                Some(self.expression(0)?)
            } else {
                None
            };
            parameters.push(Parameter {
                name,
                mutable,
                variadic,
                ty,
                default,
                span: Span {
                    start,
                    end: self.previous_end(),
                },
            });
            if self.eat_punct(',') {
                continue;
            }
            self.expect_punct(')')?;
            break;
        }
        Ok(parameters)
    }

    fn looks_like_lambda(&self) -> bool {
        self.lambda_at(self.index)
    }

    fn looks_like_async_lambda(&self) -> bool {
        self.word("async") && self.lambda_at(self.index + 1)
    }

    fn lambda_at(&self, start: usize) -> bool {
        if !self
            .tokens
            .get(start)
            .is_some_and(|token| token.kind == TokenKind::Punctuation('('))
        {
            return false;
        }
        let mut depth = 0_u32;
        for index in start..self.tokens.len() {
            match self.tokens[index].kind {
                TokenKind::Punctuation('(') => depth += 1,
                TokenKind::Punctuation(')') => {
                    depth -= 1;
                    if depth == 0 {
                        return self.tokens.get(index + 1).is_some_and(|token| {
                            token.kind == TokenKind::Operator && token.text(self.source) == "=>"
                        });
                    }
                }
                _ => {}
            }
        }
        false
    }

    fn looks_like_struct_init(&self) -> bool {
        if !self.peek_punct('{') {
            return false;
        }
        if self
            .tokens
            .get(self.index + 1)
            .is_some_and(|token| token.kind == TokenKind::Punctuation('}'))
        {
            return true;
        }
        self.tokens
            .get(self.index + 1)
            .is_some_and(|key| matches!(key.kind, TokenKind::Identifier | TokenKind::StringLiteral))
            && self
                .tokens
                .get(self.index + 2)
                .is_some_and(|colon| colon.kind == TokenKind::Punctuation(':'))
    }

    fn current(&self) -> Option<&Token> {
        self.tokens.get(self.index)
    }
    fn position(&self) -> usize {
        self.current().map_or(self.limit, |token| token.start)
    }
    fn previous_end(&self) -> usize {
        self.index
            .checked_sub(1)
            .and_then(|index| self.tokens.get(index))
            .map_or(0, |token| token.end)
    }
    fn eof(&self) -> bool {
        self.index >= self.tokens.len()
    }
    fn bump(&mut self) -> Option<Token> {
        let token = self.current().copied()?;
        self.index += 1;
        Some(token)
    }
    fn bump_if(&mut self, kind: TokenKind) -> Option<Token> {
        (self.current()?.kind == kind).then(|| self.bump().unwrap())
    }
    fn word(&self, word: &str) -> bool {
        self.current().is_some_and(|token| {
            token.kind == TokenKind::Identifier && token.text(self.source) == word
        })
    }
    fn eat_word(&mut self, word: &str) -> bool {
        if self.word(word) {
            self.bump();
            true
        } else {
            false
        }
    }
    fn take_word(&mut self) -> Option<String> {
        self.current()
            .filter(|token| token.kind == TokenKind::Identifier)
            .map(|token| token.text(self.source).to_owned())
            .filter(|_| {
                self.index += 1;
                true
            })
    }
    fn peek_punct(&self, character: char) -> bool {
        self.current()
            .is_some_and(|token| token.kind == TokenKind::Punctuation(character))
    }
    fn eat_punct(&mut self, character: char) -> bool {
        if self.peek_punct(character) {
            self.bump();
            true
        } else {
            false
        }
    }
    fn expect_punct(&mut self, character: char) -> Result<(), Vec<ParseError>> {
        if self.eat_punct(character) {
            Ok(())
        } else {
            self.fail(&format!("expected `{character}`"))
        }
    }
    fn line_break_before_current(&self) -> bool {
        self.current().is_some_and(|token| token.newline_before)
    }
    fn terminator(&mut self) -> Result<(), Vec<ParseError>> {
        if self.eat_punct(';')
            || self.line_break_before_current()
            || self.peek_punct('}')
            || self.eof()
        {
            Ok(())
        } else {
            self.fail("expected statement terminator")
        }
    }
    fn peek_operator(&self, operator: &str) -> bool {
        self.current().is_some_and(|token| {
            token.kind == TokenKind::Operator && token.text(self.source) == operator
        })
    }
    fn eat_operator(&mut self, operator: &str) -> bool {
        if self.peek_operator(operator) {
            self.bump();
            true
        } else {
            false
        }
    }
    fn expect_operator(&mut self, operator: &str) -> Result<(), Vec<ParseError>> {
        if self.eat_operator(operator) {
            Ok(())
        } else {
            self.fail(&format!("expected `{operator}`"))
        }
    }
    fn expect_word(&mut self, word: &str) -> Result<(), Vec<ParseError>> {
        if self.eat_word(word) {
            Ok(())
        } else {
            self.fail(&format!("expected `{word}`"))
        }
    }
    fn identifier(&mut self, message: &str) -> Result<(Name, usize), Vec<ParseError>> {
        let Some(token) = self.bump_if(TokenKind::Identifier) else {
            return self.fail(message);
        };
        Ok((
            Name {
                span: self.spelling(token.start, token.end),
            },
            token.start,
        ))
    }
    fn error(&self, message: &str) -> Vec<ParseError> {
        vec![ParseError {
            byte_offset: Some(self.position()),
            message: message.to_owned(),
        }]
    }
    fn fail<T>(&self, message: &str) -> Result<T, Vec<ParseError>> {
        Err(self.error(message))
    }
}

fn decode_string(raw: &str, start: usize) -> Result<String, ParseError> {
    let mut output = String::with_capacity(raw.len().saturating_sub(2));
    let mut chars = raw[1..raw.len() - 1].chars();
    while let Some(character) = chars.next() {
        if character != '\\' {
            output.push(character);
            continue;
        }
        let Some(escaped) = chars.next() else {
            return Err(ParseError {
                byte_offset: Some(start + raw.len() - 1),
                message: "unterminated string escape".to_owned(),
            });
        };
        output.push(match escaped {
            'n' => '\n',
            'r' => '\r',
            't' => '\t',
            '\\' => '\\',
            '\'' => '\'',
            '"' => '"',
            other => other,
        });
    }
    Ok(output)
}

pub(crate) fn decode_template_text(raw: &str, start: usize) -> Result<String, ParseError> {
    let mut output = String::with_capacity(raw.len());
    let mut chars = raw.char_indices().peekable();
    while let Some((index, character)) = chars.next() {
        if character != '\\' {
            output.push(character);
            continue;
        }
        let Some((_, escaped)) = chars.next() else {
            return Err(ParseError {
                byte_offset: Some(start + index),
                message: "unterminated template escape".to_owned(),
            });
        };
        if ('1'..='9').contains(&escaped)
            || (escaped == '0' && chars.peek().is_some_and(|(_, ch)| ch.is_ascii_digit()))
        {
            return Err(ParseError {
                byte_offset: Some(start + index),
                message: "invalid template escape".to_owned(),
            });
        }
        match escaped {
            'x' | 'u' => {
                let braced = escaped == 'u' && chars.peek().is_some_and(|(_, ch)| *ch == '{');
                if braced {
                    chars.next();
                }
                let required = if escaped == 'x' { 2 } else { 4 };
                let mut value = 0_u32;
                let mut count = 0;
                while let Some(&(_, ch)) = chars.peek() {
                    if braced && ch == '}' {
                        break;
                    }
                    if !braced && count == required {
                        break;
                    }
                    let Some(digit) = ch.to_digit(16) else {
                        break;
                    };
                    value = value
                        .checked_mul(16)
                        .and_then(|v| v.checked_add(digit))
                        .unwrap_or(u32::MAX);
                    chars.next();
                    count += 1;
                }
                let valid = if braced {
                    let close = chars.next();
                    count > 0 && close.is_some_and(|(_, ch)| ch == '}')
                } else {
                    count == required
                };
                if valid && escaped == 'u' && (0xd800..=0xdbff).contains(&value) {
                    let slash = chars.next();
                    let marker = chars.next();
                    let mut low = 0_u32;
                    let mut low_valid = slash.is_some_and(|(_, ch)| ch == '\\')
                        && marker.is_some_and(|(_, ch)| ch == 'u');
                    let low_braced = chars.peek().is_some_and(|(_, ch)| *ch == '{');
                    if low_braced {
                        chars.next();
                    }
                    let mut digits = 0;
                    while let Some(&(_, ch)) = chars.peek() {
                        if (low_braced && ch == '}') || (!low_braced && digits == 4) {
                            break;
                        }
                        let Some(digit) = ch.to_digit(16) else {
                            break;
                        };
                        low = low
                            .checked_mul(16)
                            .and_then(|v| v.checked_add(digit))
                            .unwrap_or(u32::MAX);
                        chars.next();
                        digits += 1;
                    }
                    low_valid &= if low_braced {
                        digits > 0 && chars.next().is_some_and(|(_, ch)| ch == '}')
                    } else {
                        digits == 4
                    };
                    if low_valid && (0xdc00..=0xdfff).contains(&low) {
                        value = 0x10000 + ((value - 0xd800) << 10) + (low - 0xdc00);
                    }
                }
                let decoded = if valid { char::from_u32(value) } else { None };
                let Some(decoded) = decoded else {
                    return Err(ParseError {
                        byte_offset: Some(start + index),
                        message: "invalid template escape".to_owned(),
                    });
                };
                output.push(decoded);
            }
            '\n' => {}
            '\r' => {
                if chars.peek().is_some_and(|(_, ch)| *ch == '\n') {
                    chars.next();
                }
            }
            other => output.push(match other {
                'n' => '\n',
                'r' => '\r',
                't' => '\t',
                'b' => '\u{0008}',
                'f' => '\u{000c}',
                'v' => '\u{000b}',
                '0' => '\0',
                ch => ch,
            }),
        }
    }
    Ok(output)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parses_declarations_and_nested_control_flow() {
        crate::isolate_test!(
            parses_declarations_and_nested_control_flow,
            __isolated_body_parses_declarations_and_nested_control_flow
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_parses_declarations_and_nested_control_flow() {
        let source = "export async func main() -> int { let mut total: int = 0; if (total == 0) { total = 1; } else { total = 2; } return total; }";
        let module = parse_module(source).unwrap();
        assert_eq!(module.items.len(), 1);
        let ItemKind::Function(function) = &module.items[0].kind else {
            panic!("expected function")
        };
        assert!(function.asynchronous);
        assert_eq!(function.body.statements.len(), 3);
    }

    #[test]
    fn preserves_constant_immutable_and_mutable_declaration_kinds() {
        crate::isolate_test!(
            preserves_constant_immutable_and_mutable_declaration_kinds,
            __isolated_body_preserves_constant_immutable_and_mutable_declaration_kinds
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_preserves_constant_immutable_and_mutable_declaration_kinds() {
        let module = parse_module(
            "const answer: int = 42;\nlet label: string = \"answer\";\nvar count: int = 0;\n",
        )
        .unwrap();
        let variables = module
            .items
            .iter()
            .map(|item| {
                let ItemKind::Variable(variable) = &item.kind else {
                    panic!("expected a module variable declaration");
                };
                variable
            })
            .collect::<Vec<_>>();

        assert_eq!(variables[0].kind, VariableKind::Constant);
        assert_eq!(variables[1].kind, VariableKind::Immutable);
        assert_eq!(variables[2].kind, VariableKind::Mutable);
        assert!(
            variables
                .iter()
                .all(|variable| { variable.ty.is_some() && variable.initializer.is_some() })
        );
    }

    #[test]
    fn parses_operator_precedence_and_associativity() {
        crate::isolate_test!(
            parses_operator_precedence_and_associativity,
            __isolated_body_parses_operator_precedence_and_associativity
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_parses_operator_precedence_and_associativity() {
        let module = parse_module("func f() { let x = a + b * c ?? d && e; }").unwrap();
        let ItemKind::Function(function) = &module.items[0].kind else {
            panic!("expected function")
        };
        let StmtKind::Variable(variable) = &function.body.statements[0].kind else {
            panic!("expected variable")
        };
        let Some(Expr {
            kind: ExprKind::Binary { operator, left, .. },
            ..
        }) = &variable.initializer
        else {
            panic!("expected expression")
        };
        assert_eq!(operator, "??");
        assert!(matches!(left.kind, ExprKind::Binary { ref operator, .. } if operator == "+"));
        let ExprKind::Binary { right, .. } = &variable.initializer.as_ref().unwrap().kind else {
            panic!("expected nullish expression")
        };
        assert!(matches!(right.kind, ExprKind::Binary { ref operator, .. } if operator == "&&"));
    }

    #[test]
    fn retains_parentheses_in_source_spans() {
        crate::isolate_test!(
            retains_parentheses_in_source_spans,
            __isolated_body_retains_parentheses_in_source_spans
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_retains_parentheses_in_source_spans() {
        let source = "func f() { let value = (a + b) * c; }";
        let module = parse_module(source).unwrap();
        let ItemKind::Function(function) = &module.items[0].kind else {
            panic!("expected function")
        };
        let StmtKind::Variable(variable) = &function.body.statements[0].kind else {
            panic!("expected variable")
        };
        let ExprKind::Binary { left, .. } = &variable.initializer.as_ref().unwrap().kind else {
            panic!("expected multiplication")
        };
        assert!(matches!(left.kind, ExprKind::Group(_)));
        assert_eq!(&source[left.span.start..left.span.end], "(a + b)");
    }

    #[test]
    fn parses_imports_once_as_module_items() {
        crate::isolate_test!(
            parses_imports_once_as_module_items,
            __isolated_body_parses_imports_once_as_module_items
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_parses_imports_once_as_module_items() {
        let source = "import { thing as local } from \"./thing\"; func f() { let text = \"import fake from 'x'\"; }";
        let module = parse_module(source).unwrap();
        let imports = imports(&module);
        assert_eq!(imports.len(), 1);
        assert_eq!(imports[0].specifier, "./thing");
        assert_eq!(imports[0].bindings[0].local_name, "local");
    }

    #[test]
    fn parses_named_reexports_using_the_product_module_contract() {
        crate::isolate_test!(
            parses_named_reexports_using_the_product_module_contract,
            __isolated_body_parses_named_reexports_using_the_product_module_contract
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_parses_named_reexports_using_the_product_module_contract() {
        let module = parse_module(
            "export { SigningKey as Key, VerificationKey } from \"std.cryptoTypes\"\n",
        )
        .unwrap();
        let imports = imports(&module);
        assert_eq!(imports.len(), 1);
        assert!(imports[0].exported);
        assert_eq!(imports[0].specifier, "std.cryptoTypes");
        assert_eq!(imports[0].bindings[0].local_name, "Key");
        assert_eq!(imports[0].bindings[1].local_name, "VerificationKey");
    }

    #[test]
    fn parses_nested_template_interpolations_as_source_spanned_expressions() {
        crate::isolate_test!(
            parses_nested_template_interpolations_as_source_spanned_expressions,
            __isolated_body_parses_nested_template_interpolations_as_source_spanned_expressions
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_parses_nested_template_interpolations_as_source_spanned_expressions() {
        let source = r#"func render(name: string) { let text = `outer ${`inner ${name}`}`; }"#;
        let module = parse_module(source).unwrap();
        let ItemKind::Function(function) = &module.items[0].kind else {
            panic!("expected function")
        };
        let StmtKind::Variable(variable) = &function.body.statements[0].kind else {
            panic!("expected variable")
        };
        let ExprKind::Template(parts) = &variable.initializer.as_ref().unwrap().kind else {
            panic!("expected template expression")
        };
        assert_eq!(parts.len(), 2);
        let TemplatePart::Text(text_span) = &parts[0] else {
            panic!("expected source-backed template text")
        };
        assert_eq!(module.span_text(*text_span), "outer ");
        let TemplatePart::Expression(inner_template) = &parts[1] else {
            panic!("expected outer interpolation")
        };
        let ExprKind::Template(inner_parts) = &inner_template.kind else {
            panic!("expected nested template")
        };
        let TemplatePart::Expression(name) = &inner_parts[1] else {
            panic!("expected nested name expression")
        };
        assert_eq!(&source[name.span.start..name.span.end], "name");
    }

    #[test]
    fn rejects_invalid_template_expression_at_global_source_offset() {
        crate::isolate_test!(
            rejects_invalid_template_expression_at_global_source_offset,
            __isolated_body_rejects_invalid_template_expression_at_global_source_offset
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_rejects_invalid_template_expression_at_global_source_offset() {
        let source = "func render() { let text = `value ${1 + }`; }";
        let errors = parse_module(source).unwrap_err();

        assert_eq!(errors.len(), 1);
        assert_eq!(errors[0].byte_offset, source.find('}'));
    }

    #[test]
    fn syntax_errors_do_not_publish_a_partial_module() {
        crate::isolate_test!(
            syntax_errors_do_not_publish_a_partial_module,
            __isolated_body_syntax_errors_do_not_publish_a_partial_module
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_syntax_errors_do_not_publish_a_partial_module() {
        let error = parse_module("func f() { let x = a + ; }").unwrap_err();
        assert_eq!(error.len(), 1);
        assert!(error[0].byte_offset.is_some());
    }

    #[test]
    fn parses_language_generics_function_types_unions_and_payload_enums() {
        crate::isolate_test!(
            parses_language_generics_function_types_unions_and_payload_enums,
            __isolated_body_parses_language_generics_function_types_unions_and_payload_enums
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_parses_language_generics_function_types_unions_and_payload_enums() {
        let source = "export enum Option<T> { None, Some(T) }\nexport type JsonValue = bool | string | [JsonValue];\nexport func map<T, U>(value: T, callback: func(T) -> U) -> Option<U> { return Option<U> { Some: callback(value) }; }";
        let module = parse_module(source).unwrap();
        assert_eq!(module.items.len(), 3);
        let ItemKind::Enum(declaration) = &module.items[0].kind else {
            panic!("expected generic enum")
        };
        assert_eq!(
            declaration
                .type_parameters
                .iter()
                .map(|name| module.name_text(*name))
                .collect::<Vec<_>>(),
            ["T"]
        );
        assert_eq!(declaration.variants[1].payload.len(), 1);
        let ItemKind::TypeAlias(alias) = &module.items[1].kind else {
            panic!("expected union alias")
        };
        assert!(matches!(alias.ty.kind, TypeKind::Union(_)));
        let ItemKind::Function(function) = &module.items[2].kind else {
            panic!("expected generic function")
        };
        assert_eq!(
            function
                .type_parameters
                .iter()
                .map(|name| module.name_text(*name))
                .collect::<Vec<_>>(),
            ["T", "U"]
        );
    }

    #[test]
    fn parses_enum_match_patterns_and_arm_local_payload_names() {
        crate::isolate_test!(
            parses_enum_match_patterns_and_arm_local_payload_names,
            __isolated_body_parses_enum_match_patterns_and_arm_local_payload_names
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_parses_enum_match_patterns_and_arm_local_payload_names() {
        let source = "func inspect(value: JsonValue) { match value {\nJsonValue::Null => { return; }\nJsonValue::Bool(flag) => { use(flag); }\nJsonValue::Array(_) => { return; }\n_ => { return; }\n} }";
        let module = parse_module(source).unwrap();
        let ItemKind::Function(function) = &module.items[0].kind else {
            panic!("expected function")
        };
        let StmtKind::Match { value, arms } = &function.body.statements[0].kind else {
            panic!("expected match statement")
        };
        assert!(matches!(value.kind, ExprKind::Name(_)));
        assert_eq!(arms.len(), 4);
        assert!(matches!(
            arms[0].pattern,
            MatchPattern::EnumVariant { ref payload, .. } if payload.is_empty()
        ));
        assert!(matches!(
            arms[1].pattern,
            MatchPattern::EnumVariant { ref payload, .. }
                if payload.len() == 1
                    && payload[0].is_some_and(|name| module.name_text(name) == "flag")
        ));
        assert!(matches!(
            arms[2].pattern,
            MatchPattern::EnumVariant { ref payload, .. }
                if payload.len() == 1 && payload[0].is_none()
        ));
        assert!(matches!(arms[3].pattern, MatchPattern::Wildcard(_)));
    }

    #[test]
    fn parses_match_arms_without_explicit_separators() {
        crate::isolate_test!(
            parses_match_arms_without_explicit_separators,
            __isolated_body_parses_match_arms_without_explicit_separators
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_parses_match_arms_without_explicit_separators() {
        let source = "enum State { Ready, Done } func inspect(value: State) { match value { State::Ready => {} State::Done => {} } }";
        let module = parse_module(source).unwrap();
        let ItemKind::Function(function) = &module.items[1].kind else {
            panic!("expected function")
        };
        let StmtKind::Match { arms, .. } = &function.body.statements[0].kind else {
            panic!("expected match statement")
        };
        assert_eq!(arms.len(), 2);
    }

    #[test]
    fn parses_typed_arrow_functions_and_newline_terminated_statements() {
        crate::isolate_test!(
            parses_typed_arrow_functions_and_newline_terminated_statements,
            __isolated_body_parses_typed_arrow_functions_and_newline_terminated_statements
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_parses_typed_arrow_functions_and_newline_terminated_statements() {
        let module = parse_module(
            "func bind() -> func(Request, Response) -> void { return (req: Request, res: Response) => { send(req, res)\n};\n}",
        ).unwrap();
        let ItemKind::Function(function) = &module.items[0].kind else {
            panic!("expected function")
        };
        let StmtKind::Return(Some(value)) = &function.body.statements[0].kind else {
            panic!("expected returned lambda")
        };
        assert!(matches!(value.kind, ExprKind::Lambda { .. }));
    }

    #[test]
    fn parses_interfaces_impl_methods_and_defaulted_fields() {
        crate::isolate_test!(
            parses_interfaces_impl_methods_and_defaulted_fields,
            __isolated_body_parses_interfaces_impl_methods_and_defaulted_fields
        );
    }

    #[test]
    fn parses_current_http_standard_library_sources() {
        crate::isolate_test!(
            parses_current_http_standard_library_sources,
            __isolated_body_parses_current_http_standard_library_sources
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_parses_current_http_standard_library_sources() {
        for source in [
            include_str!("../../vj/rust/std/http.vj"),
            include_str!("../../vj/rust/std/httpTypes.vj"),
            include_str!("../../vj/cpp/std/http.vj"),
        ] {
            if let Err(errors) = parse_module(source) {
                panic!("current HTTP standard-library source did not parse: {errors:?}");
            }
        }
    }

    #[test]
    fn parses_vjblog_api_source() {
        crate::isolate_test!(
            parses_vjblog_api_source,
            __isolated_body_parses_vjblog_api_source
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_parses_vjblog_api_source() {
        if let Err(errors) = parse_module(include_str!("../../../vjblog/api.vj")) {
            panic!("VJBlog API source did not parse: {errors:?}");
        }
    }

    #[allow(dead_code)]
    fn __isolated_body_parses_interfaces_impl_methods_and_defaulted_fields() {
        let module = parse_module(
            "interface Store { func read(self: Store, key: string) -> string?; }\nstruct StoreImpl { cached: bool = false, }\nimpl Store for StoreImpl { func read(self: StoreImpl, key: string) -> string? { return null; } }",
        ).unwrap();
        let ItemKind::Interface(interface) = &module.items[0].kind else {
            panic!("expected interface declaration")
        };
        assert_eq!(module.name_text(interface.name), "Store");
        assert_eq!(interface.methods.len(), 1);
        let ItemKind::Struct(definition) = &module.items[1].kind else {
            panic!("expected struct declaration")
        };
        assert!(definition.fields[0].default.is_some());
        let ItemKind::Impl(implementation) = &module.items[2].kind else {
            panic!("expected impl declaration")
        };
        assert!(implementation.interface_type.is_some());
        assert_eq!(implementation.methods.len(), 1);
    }
}
