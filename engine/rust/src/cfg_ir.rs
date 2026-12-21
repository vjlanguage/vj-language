//! Typed control-flow IR for the replacement compiler.
//!
//! Lowering consumes resolved typed HIR. It emits explicit basic blocks,
//! control-flow terminators, typed temporary values, and local/global slots.
//! No source-name resolution or type inference occurs in this phase.

use crate::cfg_liveness::{
    CfgFunctionIdentity, CfgLivenessError, CfgSuspensionLiveness, analyze_cfg_async_liveness,
};
use crate::module_graph::{HostModule, ModuleId};
use crate::semantic::{DeclarationId, LocalBindingId, MethodDeclarationId, ModuleBinding, ResolvedValue};
use crate::syntax::Span;
use crate::typed_hir::{
    CaptureMode, ClosureCodeId, TypedBlock, TypedCapture, TypedExpr, TypedExprKind, TypedFunction,
    TypedHirError, TypedModuleItem, TypedPlacePath, TypedPlaceProjection, TypedPlaceRoot,
    TypedProgram, TypedStmt, TypedStmtKind, TypedTemplatePart,
};
use crate::types::{BuiltinType, TypeId, TypeKind, TypeStore};
use serde::{Deserialize, Serialize};
use std::collections::HashMap;
use std::sync::{Arc, OnceLock};

#[derive(Clone, Copy, Debug, Eq, Hash, Ord, PartialEq, PartialOrd, Serialize, Deserialize)]
pub struct CfgBlockId(pub usize);

#[derive(Clone, Copy, Debug, Eq, Hash, Ord, PartialEq, PartialOrd, Serialize, Deserialize)]
pub struct CfgValueId(pub usize);

#[derive(Clone, Copy, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct CfgValue {
    pub id: CfgValueId,
    pub ty: TypeId,
}

pub(crate) type SuspensionLivenessIndex =
    HashMap<(CfgFunctionIdentity, CfgBlockId), CfgSuspensionLiveness>;

struct CheckedSuspensionLiveness {
    modules: Arc<Vec<TypedCfgModule>>,
    index: Result<Arc<SuspensionLivenessIndex>, CfgLivenessError>,
}

#[derive(Clone)]
pub struct TypedCfgProgram {
    pub modules: Arc<Vec<TypedCfgModule>>,
    pub initialization_order: Arc<Vec<ModuleId>>,
    /// Host ABI declarations required by resolved host calls in this program.
    pub host_modules: Arc<Vec<HostModule>>,
    source_buffers: Arc<HashMap<ModuleId, Arc<str>>>,
    #[cfg(feature = "solution-native-baseline")]
    string_literals: Arc<Vec<Arc<str>>>,
    #[cfg(feature = "solution-native-baseline")]
    string_literal_ids: Arc<HashMap<Arc<str>, usize>>,
    diagnostic_function_names: Arc<HashMap<DeclarationId, String>>,
    enum_variant_payload_counts: Arc<HashMap<(DeclarationId, usize), usize>>,
    enum_payload_layouts: Arc<HashMap<DeclarationId, Arc<[usize]>>>,
    declaration_index: OnceLock<(
        Arc<Vec<TypedCfgModule>>,
        Arc<HashMap<DeclarationId, (usize, usize, bool)>>,
    )>,
    #[cfg(feature = "solution-native-baseline")]
    pub(crate) native_struct_sites: Arc<OnceLock<crate::native_baseline::NativeStructSites>>,
    suspension_liveness: Arc<OnceLock<CheckedSuspensionLiveness>>,
    types: Arc<TypeStore>,
}

impl TypedCfgProgram {
    pub(crate) fn function_by_declaration(
        &self,
        declaration: DeclarationId,
    ) -> Option<&TypedCfgFunction> {
        let (indexed_modules, index) = self.declaration_index.get_or_init(|| {
            let modules = self.modules.clone();
            let mut index = HashMap::new();
            for (module_index, module) in modules.iter().enumerate() {
                for (function_index, function) in module.functions.iter().enumerate() {
                    if function.method.is_none()
                        && let Some(declaration) = function.declaration
                    {
                        index
                            .entry(declaration)
                            .or_insert((module_index, function_index, false));
                    }
                }
                for (function_index, function) in module.closures.iter().enumerate() {
                    if let Some(declaration) = function
                        .closure_code
                        .and_then(typed_cfg_closure_declaration)
                    {
                        index
                            .entry(declaration)
                            .or_insert((module_index, function_index, true));
                    }
                }
            }
            (modules, Arc::new(index))
        });
        if !Arc::ptr_eq(indexed_modules, &self.modules) {
            return self
                .modules
                .iter()
                .flat_map(|module| module.functions.iter().chain(&module.closures))
                .find(|function| {
                    (function.method.is_none() && function.declaration == Some(declaration))
                        || function
                            .closure_code
                            .and_then(typed_cfg_closure_declaration)
                            == Some(declaration)
                });
        }
        let &(module_index, function_index, is_closure) = index.get(&declaration)?;
        let module = self.modules.get(module_index)?;
        if is_closure {
            module.closures.get(function_index)
        } else {
            module.functions.get(function_index)
        }
    }

    pub(crate) fn suspension_liveness_index(
        &self,
    ) -> Result<Arc<SuspensionLivenessIndex>, CfgLivenessError> {
        let analyze = || {
            analyze_cfg_async_liveness(self).map(|functions| {
                Arc::new(
                    functions
                        .into_iter()
                        .flat_map(|function| {
                            let identity = function.function;
                            function.suspensions.into_iter().map(move |suspension| {
                                ((identity, suspension.block), suspension)
                            })
                        })
                        .collect(),
                )
            })
        };
        let cached = self.suspension_liveness.get_or_init(|| CheckedSuspensionLiveness {
            modules: Arc::clone(&self.modules),
            index: analyze(),
        });
        if Arc::ptr_eq(&cached.modules, &self.modules) {
            cached.index.clone()
        } else {
            analyze()
        }
    }

    /// The immutable type owner remains alive with this CFG, including when
    /// the CFG is retained independently for background compilation.
    pub fn types(&self) -> &TypeStore {
        &self.types
    }

    pub(crate) fn type_owner(&self) -> &Arc<TypeStore> {
        &self.types
    }

    pub fn source_text(&self, module: ModuleId, span: Span) -> Option<&str> {
        self.source_buffers.get(&module)?.get(span.start..span.end)
    }

    pub(crate) fn global_type(&self, declaration: &DeclarationId) -> Option<TypeId> {
        self.modules
            .iter()
            .flat_map(|module| &module.globals)
            .find(|global| global.declaration == *declaration)
            .map(|global| global.ty)
    }

    pub(crate) fn enum_variant_payload_count(
        &self,
        declaration: DeclarationId,
        variant: usize,
    ) -> Option<usize> {
        self.enum_payload_layouts
            .get(&declaration)?
            .get(variant)
            .copied()
    }

    pub(crate) fn source_buffers(&self) -> &HashMap<ModuleId, Arc<str>> {
        &self.source_buffers
    }

    pub(crate) fn function_names(&self) -> &HashMap<DeclarationId, String> {
        &self.diagnostic_function_names
    }

    pub(crate) fn diagnostic_function_name(&self, declaration: DeclarationId) -> Option<&str> {
        self.diagnostic_function_names
            .get(&declaration)
            .map(String::as_str)
    }

    pub(crate) fn enum_variant_payload_counts(&self) -> &HashMap<(DeclarationId, usize), usize> {
        &self.enum_variant_payload_counts
    }

    pub(crate) fn enum_payload_layout(&self, declaration: DeclarationId) -> Option<&[usize]> {
        self.enum_payload_layouts
            .get(&declaration)
            .map(AsRef::as_ref)
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn string_literal_id(&self, value: &str) -> Option<usize> {
        self.string_literal_ids.get(value).copied()
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn string_literal(&self, id: usize) -> Option<Arc<str>> {
        self.string_literals.get(id).cloned()
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn string_literal_count(&self) -> usize {
        self.string_literals.len()
    }

    #[cfg(test)]
    pub(crate) fn from_parts(
        types: Arc<TypeStore>,
        modules: Vec<TypedCfgModule>,
        initialization_order: Vec<ModuleId>,
        host_modules: Vec<HostModule>,
        source_buffers: HashMap<ModuleId, Arc<str>>,
        enum_variant_payload_counts: HashMap<(DeclarationId, usize), usize>,
    ) -> TypedCfgProgram {
        let modules = Arc::new(modules);
        #[cfg(feature = "solution-native-baseline")]
        let (string_literals, string_literal_ids) = index_string_literals(&modules);
        TypedCfgProgram {
            modules,
            initialization_order: Arc::new(initialization_order),
            host_modules: Arc::new(host_modules),
            source_buffers: Arc::new(source_buffers),
            #[cfg(feature = "solution-native-baseline")]
            string_literals: Arc::new(string_literals),
            #[cfg(feature = "solution-native-baseline")]
            string_literal_ids: Arc::new(string_literal_ids),
            diagnostic_function_names: Arc::new(HashMap::new()),
            enum_payload_layouts: Arc::new(index_enum_payload_layouts(
                &enum_variant_payload_counts,
            )),
            enum_variant_payload_counts: Arc::new(enum_variant_payload_counts),
            declaration_index: OnceLock::new(),
            suspension_liveness: Arc::new(OnceLock::new()),
            #[cfg(feature = "solution-native-baseline")]
            native_struct_sites: Arc::new(OnceLock::new()),
            types,
        }
    }

    pub(crate) fn from_shared_parts(
        types: Arc<TypeStore>,
        modules: Arc<Vec<TypedCfgModule>>,
        initialization_order: Arc<Vec<ModuleId>>,
        host_modules: Arc<Vec<HostModule>>,
        source_buffers: Arc<HashMap<ModuleId, Arc<str>>>,
        diagnostic_function_names: Arc<HashMap<DeclarationId, String>>,
        enum_variant_payload_counts: Arc<HashMap<(DeclarationId, usize), usize>>,
    ) -> TypedCfgProgram {
        #[cfg(feature = "solution-native-baseline")]
        let (string_literals, string_literal_ids) = index_string_literals(&modules);
        TypedCfgProgram {
            modules,
            initialization_order,
            host_modules,
            source_buffers,
            #[cfg(feature = "solution-native-baseline")]
            string_literals: Arc::new(string_literals),
            #[cfg(feature = "solution-native-baseline")]
            string_literal_ids: Arc::new(string_literal_ids),
            diagnostic_function_names,
            enum_payload_layouts: Arc::new(index_enum_payload_layouts(
                &enum_variant_payload_counts,
            )),
            enum_variant_payload_counts,
            declaration_index: OnceLock::new(),
            suspension_liveness: Arc::new(OnceLock::new()),
            #[cfg(feature = "solution-native-baseline")]
            native_struct_sites: Arc::new(OnceLock::new()),
            types,
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
fn index_string_literals(modules: &[TypedCfgModule]) -> (Vec<Arc<str>>, HashMap<Arc<str>, usize>) {
    fn insert_string_literal(
        value: &str,
        literals: &mut Vec<Arc<str>>,
        ids: &mut HashMap<Arc<str>, usize>,
    ) {
        if ids.contains_key(value) {
            return;
        }
        let value: Arc<str> = Arc::from(value);
        let id = literals.len();
        ids.insert(Arc::clone(&value), id);
        literals.push(value);
    }

    let mut literals = Vec::new();
    let mut ids = HashMap::new();
    for module in modules {
        for constant in &module.constants {
            if let crate::constant_analysis::ConstantValue::String(value) = &constant.value {
                insert_string_literal(value, &mut literals, &mut ids);
            }
        }
        for function in module
            .initializer
            .iter()
            .chain(&module.functions)
            .chain(&module.closures)
        {
            for instruction in function.blocks.iter().flat_map(|block| &block.instructions) {
                if let CfgInstructionKind::Literal(CfgLiteral::String(value)) = &instruction.kind {
                    insert_string_literal(value, &mut literals, &mut ids);
                }
            }
        }
    }
    (literals, ids)
}

fn index_enum_payload_layouts(
    payload_counts: &HashMap<(DeclarationId, usize), usize>,
) -> HashMap<DeclarationId, Arc<[usize]>> {
    let mut grouped = HashMap::<DeclarationId, Vec<(usize, usize)>>::new();
    for ((declaration, variant), payload_count) in payload_counts {
        grouped
            .entry(*declaration)
            .or_default()
            .push((*variant, *payload_count));
    }

    grouped
        .into_iter()
        .filter_map(|(declaration, mut variants)| {
            variants.sort_unstable_by_key(|(variant, _)| *variant);
            variants
                .iter()
                .enumerate()
                .all(|(index, (variant, _))| index == *variant)
                .then(|| {
                    (
                        declaration,
                        Arc::from(
                            variants
                                .into_iter()
                                .map(|(_, payload_count)| payload_count)
                                .collect::<Vec<_>>(),
                        ),
                    )
                })
        })
        .collect()
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct TypedCfgModule {
    pub module: ModuleId,
    pub constants: Vec<TypedCfgConstant>,
    pub globals: Vec<TypedCfgGlobal>,
    pub initializer: Option<TypedCfgFunction>,
    pub functions: Vec<TypedCfgFunction>,
    pub closures: Vec<TypedCfgFunction>,
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct TypedCfgConstant {
    pub declaration: DeclarationId,
    pub ty: TypeId,
    pub value: crate::constant_analysis::ConstantValue,
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct TypedCfgGlobal {
    pub declaration: DeclarationId,
    pub ty: TypeId,
    pub mutable: bool,
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct TypedCfgFunction {
    pub module: ModuleId,
    /// Source functions have a declaration identity; module initializers do not.
    pub declaration: Option<DeclarationId>,
    pub method: Option<MethodDeclarationId>,
    pub implementation_target: Option<DeclarationId>,
    pub implementation_interface: Option<DeclarationId>,
    pub method_name: Option<String>,
    pub closure_code: Option<ClosureCodeId>,
    pub asynchronous: bool,
    pub parameters: Vec<crate::typed_hir::TypedParameter>,
    pub captures: Vec<TypedCapture>,
    /// `None` is reserved for module-initializer procedures.
    pub result: Option<TypeId>,
    pub entry: CfgBlockId,
    pub locals: Vec<CfgLocal>,
    /// Number of function-local runtime slots. Slots are dense and private to
    /// this function; semantic binding identities remain available in `locals`.
    pub local_count: usize,
    /// Dense upper bound for the function's SSA temporary identifiers.
    pub value_count: usize,
    pub blocks: Vec<CfgBasicBlock>,
}

impl TypedCfgFunction {
    pub fn slot_for_binding(&self, binding: LocalBindingId) -> Option<LocalSlotId> {
        self.locals
            .binary_search_by_key(&binding, |local| local.binding)
            .ok()
            .map(|index| self.locals[index].slot)
    }
}

#[derive(Clone, Copy, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct CfgLocal {
    pub binding: LocalBindingId,
    pub slot: LocalSlotId,
    pub ty: TypeId,
}

#[derive(Clone, Copy, Debug, Eq, Hash, Ord, PartialEq, PartialOrd, Serialize, Deserialize)]
pub struct LocalSlotId(pub usize);

#[derive(Clone, Copy, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct CfgCapture {
    pub slot: LocalSlotId,
    pub mode: CaptureMode,
    pub ty: TypeId,
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct CfgBasicBlock {
    pub id: CfgBlockId,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub exception_target: Option<CfgBlockId>,
    pub instructions: Vec<CfgInstruction>,
    pub terminator: CfgTerminator,
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct CfgInstruction {
    pub source: Span,
    pub result: Option<CfgValue>,
    pub kind: CfgInstructionKind,
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub enum CfgInstructionKind {
    Literal(CfgLiteral),
    LoadResolved(ResolvedValue),
    LoadLocal(LocalSlotId),
    LocalInitialized(LocalSlotId),
    StoreLocal {
        slot: LocalSlotId,
        value: CfgValue,
    },
    StoreGlobal {
        declaration: DeclarationId,
        value: CfgValue,
    },
    ClearArrayIteration(CfgBlockId),
    Unary {
        operator: String,
        operand: CfgValue,
    },
    OptionalWrap(CfgValue),
    OptionalUnwrap(CfgValue),
    Binary {
        operator: String,
        left: CfgValue,
        right: CfgValue,
    },
    Call {
        callee: CfgValue,
        arguments: Vec<CfgCallArgument>,
    },
    InterfaceCall {
        #[serde(default, skip_serializing_if = "Option::is_none")]
        direct_method: Option<MethodDeclarationId>,
        interface: Option<DeclarationId>,
        implementation_target: Option<DeclarationId>,
        method: String,
        receiver: CfgValue,
        arguments: Vec<CfgCallArgument>,
    },
    CallableNarrow(CfgValue),
    CheckedCast(CfgValue),
    MakeClosure {
        code: ClosureCodeId,
        captures: Vec<CfgCapture>,
    },
    MakeArray(Vec<CfgValue>),
    MakeObject(Vec<(String, CfgValue)>),
    MakeStruct {
        declaration: DeclarationId,
        fields: Vec<(String, usize, CfgValue)>,
    },
    Template(Vec<CfgTemplatePart>),
    Index {
        receiver: CfgValue,
        index: CfgValue,
    },
    StructField {
        receiver: CfgValue,
        name: String,
        field_index: usize,
    },
    EnumPayload {
        value: CfgValue,
        declaration: DeclarationId,
        variant_index: usize,
        payload_index: usize,
    },
    Phi(Vec<CfgPhiInput>),
    ResumeValue,
    ArrayAppend {
        slot: LocalSlotId,
        value: CfgValue,
    },
    ArraySet {
        slot: LocalSlotId,
        index: CfgValue,
        value: CfgValue,
    },
    StructSet {
        slot: LocalSlotId,
        name: String,
        field_index: usize,
        value: CfgValue,
    },
    ArrayReplace {
        receiver: CfgValue,
        index: CfgValue,
        value: CfgValue,
    },
    StructReplace {
        receiver: CfgValue,
        name: String,
        field_index: usize,
        field_type: TypeId,
        value: CfgValue,
    },
    ArrayLength(CfgValue),
}

/// A call operand whose ownership may be transferred into the callee frame.
/// `transfer` is set only when CFG liveness proves this is the operand's final
/// use and it occurs only once in the call. Otherwise execution borrows by
/// cloning the runtime value, preserving the caller's SSA slot.
#[derive(Clone, Copy, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct CfgCallArgument {
    pub value: CfgValue,
    pub transfer: bool,
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub enum CfgLiteral {
    Integer(String),
    Float(String),
    String(Arc<str>),
    Boolean(bool),
    Null,
    Undefined,
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub enum CfgTemplatePart {
    Text(Span),
    Value(CfgValue),
}

#[derive(Clone, Copy, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct CfgPhiInput {
    pub predecessor: CfgBlockId,
    pub value: CfgValue,
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub enum CfgTerminator {
    Jump(CfgBlockId),
    Branch {
        condition: CfgValue,
        if_true: CfgBlockId,
        if_false: CfgBlockId,
    },
    Return(Option<CfgValue>),
    Suspend {
        task: CfgValue,
        task_type: TypeId,
        result_type: TypeId,
        resume: CfgBlockId,
        cancel: CfgBlockId,
    },
    Cancelled,
    ForEachArray {
        iterable: CfgValue,
        slot: LocalSlotId,
        body: CfgBlockId,
        exit: CfgBlockId,
    },
    EnumMatch {
        value: CfgValue,
        declaration: DeclarationId,
        targets: Vec<Option<CfgBlockId>>,
        wildcard: Option<CfgBlockId>,
    },
    Unreachable,
    Failure(CfgValue),
    Catch(Vec<CfgCatch>),
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct CfgCatch {
    pub filter: Option<TypeId>,
    pub binding: Option<LocalSlotId>,
    pub target: CfgBlockId,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum CfgLoweringError {
    MissingTaskType,
    InvalidCheckedControlFlow,
    UnsupportedCheckedForm,
    ValueIndexExhausted,
    BlockIndexExhausted,
    NoOpenBlock,
    BlockAlreadyTerminated,
    InvalidLoopControl,
    UnexpectedNonVoidFallthrough,
}

impl From<TypedHirError> for CfgLoweringError {
    fn from(_: TypedHirError) -> Self {
        Self::InvalidCheckedControlFlow
    }
}

/// Lower fully checked HIR to explicit typed control flow.
pub fn lower_typed_hir<'checked, 'session>(
    hir: &TypedProgram<'checked, 'session>,
) -> Result<TypedCfgProgram, CfgLoweringError> {
    let types = hir.types();
    let mut modules = Vec::with_capacity(hir.modules.len());
    for module in &hir.modules {
        let mut constants = Vec::new();
        let mut globals = Vec::new();
        let mut initializer = FunctionBuilder::new(
            FunctionIdentity {
                module: module.module,
                declaration: None,
                method: None,
                implementation_target: None,
                implementation_interface: None,
                method_name: None,
                closure_code: None,
                asynchronous: false,
            },
            Vec::new(),
            Vec::new(),
            None,
            types,
        )?;
        initializer.cleanup_scopes.push(Vec::new());
        let mut has_initializer = false;
        for item in &module.initializers {
            match item {
                TypedModuleItem::Constant {
                    declaration,
                    ty,
                    value,
                } => constants.push(TypedCfgConstant {
                    declaration: *declaration,
                    ty: *ty,
                    value: value.clone(),
                }),
                TypedModuleItem::Variable {
                    declaration,
                    kind,
                    ty,
                    initializer: expression,
                } => {
                    globals.push(TypedCfgGlobal {
                        declaration: *declaration,
                        ty: *ty,
                        mutable: *kind == crate::syntax::VariableKind::Mutable,
                    });
                    let value = initializer.expression(expression)?;
                    initializer.emit(
                        expression.span,
                        None,
                        CfgInstructionKind::StoreGlobal {
                            declaration: *declaration,
                            value,
                        },
                    )?;
                    has_initializer = true;
                }
                TypedModuleItem::Statement(statement) => {
                    initializer.statement(statement)?;
                    has_initializer = true;
                }
            }
        }
        let initializer = if has_initializer {
            if initializer.current.is_some() {
                initializer.run_cleanup_scope(0)?;
            }
            initializer.cleanup_scopes.pop();
            Some(initializer.finish_initializer()?)
        } else {
            None
        };
        let functions = module
            .functions
            .iter()
            .map(|function| lower_function(function, types))
            .collect::<Result<_, _>>()?;
        let closures = module
            .closures
            .iter()
            .map(|closure| lower_closure(closure, types))
            .collect::<Result<_, _>>()?;
        modules.push(TypedCfgModule {
            module: module.module,
            constants,
            globals,
            initializer,
            functions,
            closures,
        });
    }
    let enum_variant_payload_counts = hir.enum_variant_payload_counts();
    let enum_payload_layouts = index_enum_payload_layouts(&enum_variant_payload_counts);
    let modules = Arc::new(modules);
    #[cfg(feature = "solution-native-baseline")]
    let (string_literals, string_literal_ids) = index_string_literals(&modules);
    Ok(TypedCfgProgram {
        modules,
        initialization_order: Arc::new(hir.initialization_order.clone()),
        host_modules: Arc::new(hir.host_modules()),
        source_buffers: Arc::new(hir.source_buffers()),
        #[cfg(feature = "solution-native-baseline")]
        string_literals: Arc::new(string_literals),
        #[cfg(feature = "solution-native-baseline")]
        string_literal_ids: Arc::new(string_literal_ids),
        diagnostic_function_names: Arc::new(hir.diagnostic_function_names()),
        enum_variant_payload_counts: Arc::new(enum_variant_payload_counts),
        enum_payload_layouts: Arc::new(enum_payload_layouts),
        declaration_index: OnceLock::new(),
        suspension_liveness: Arc::new(OnceLock::new()),
        #[cfg(feature = "solution-native-baseline")]
        native_struct_sites: Arc::new(OnceLock::new()),
        types: Arc::clone(hir.type_owner()),
    })
}

pub(crate) fn typed_cfg_closure_declaration(code: ClosureCodeId) -> Option<DeclarationId> {
    const SYNTHETIC_CLOSURE_DECLARATION_BIT: u32 = 1 << 31;
    let span_start = u32::try_from(code.span.start).ok()?;
    if span_start & SYNTHETIC_CLOSURE_DECLARATION_BIT != 0 {
        return None;
    }
    Some(DeclarationId {
        module: code.module,
        item_index: (SYNTHETIC_CLOSURE_DECLARATION_BIT | span_start) as usize,
    })
}

fn lower_function(
    function: &TypedFunction,
    types: &TypeStore,
) -> Result<TypedCfgFunction, CfgLoweringError> {
    let mut builder = FunctionBuilder::new(
        FunctionIdentity {
            module: function.declaration.module,
            declaration: Some(function.declaration),
            method: function.method,
            implementation_target: function.implementation_target,
            implementation_interface: function.implementation_interface,
            method_name: function.method_name.clone(),
            closure_code: None,
            asynchronous: function.asynchronous,
        },
        function.parameters.clone(),
        Vec::new(),
        Some(function.result),
        types,
    )?;
    for (binding, default) in &function.defaults {
        builder.default_parameter(*binding, default)?;
    }
    builder.block(&function.body)?;
    builder.finish_function(function.result)
}

fn lower_closure(
    closure: &crate::typed_hir::TypedClosure,
    types: &TypeStore,
) -> Result<TypedCfgFunction, CfgLoweringError> {
    let mut builder = FunctionBuilder::new(
        FunctionIdentity {
            module: closure.code.module,
            declaration: None,
            method: None,
            implementation_target: None,
            implementation_interface: None,
            method_name: None,
            closure_code: Some(closure.code),
            asynchronous: closure.asynchronous,
        },
        closure.parameters.clone(),
        closure.captures.clone(),
        Some(closure.result),
        types,
    )?;
    match &closure.body {
        crate::typed_hir::TypedClosureBody::Block(body) => builder.block(body)?,
        crate::typed_hir::TypedClosureBody::Expression(expression) => {
            let value = builder.expression(expression)?;
            builder.terminate(CfgTerminator::Return(Some(value)))?;
        }
    }
    builder.finish_function(closure.result)
}

#[derive(Clone, Copy)]
struct LoopTargets {
    break_target: CfgBlockId,
    continue_target: CfgBlockId,
    cleanup_scope_depth: usize,
}

#[derive(Clone)]
enum LoweredPlaceProjection {
    ArrayIndex {
        receiver: Option<CfgValue>,
        index: CfgValue,
        owner_type: TypeId,
        value_type: TypeId,
    },
    StructField {
        receiver: Option<CfgValue>,
        name: String,
        field_index: usize,
        owner_type: TypeId,
        value_type: TypeId,
    },
}

#[derive(Clone, Copy)]
enum LoweredPlaceRoot {
    Local(LocalSlotId),
    Global(DeclarationId),
}

#[derive(Default)]
struct BuildingBlock {
    exception_target: Option<CfgBlockId>,
    instructions: Vec<CfgInstruction>,
    terminator: Option<CfgTerminator>,
}

#[derive(Clone)]
struct FunctionIdentity {
    module: ModuleId,
    declaration: Option<DeclarationId>,
    method: Option<MethodDeclarationId>,
    implementation_target: Option<DeclarationId>,
    implementation_interface: Option<DeclarationId>,
    method_name: Option<String>,
    closure_code: Option<ClosureCodeId>,
    asynchronous: bool,
}

struct FunctionBuilder<'a> {
    module: ModuleId,
    declaration: Option<DeclarationId>,
    method: Option<MethodDeclarationId>,
    implementation_target: Option<DeclarationId>,
    implementation_interface: Option<DeclarationId>,
    method_name: Option<String>,
    closure_code: Option<ClosureCodeId>,
    asynchronous: bool,
    parameters: Vec<crate::typed_hir::TypedParameter>,
    captures: Vec<TypedCapture>,
    result: Option<TypeId>,
    types: &'a TypeStore,
    blocks: Vec<BuildingBlock>,
    current: Option<CfgBlockId>,
    next_value: usize,
    locals: HashMap<LocalBindingId, TypeId>,
    local_slots: HashMap<LocalBindingId, LocalSlotId>,
    loops: Vec<LoopTargets>,
    cleanup_scopes: Vec<Vec<TypedBlock>>,
    exception_target: Option<CfgBlockId>,
}

impl<'a> FunctionBuilder<'a> {
    fn new(
        identity: FunctionIdentity,
        parameters: Vec<crate::typed_hir::TypedParameter>,
        captures: Vec<TypedCapture>,
        result: Option<TypeId>,
        types: &'a TypeStore,
    ) -> Result<Self, CfgLoweringError> {
        let mut builder = Self {
            module: identity.module,
            declaration: identity.declaration,
            method: identity.method,
            implementation_target: identity.implementation_target,
            implementation_interface: identity.implementation_interface,
            method_name: identity.method_name,
            closure_code: identity.closure_code,
            asynchronous: identity.asynchronous,
            parameters,
            captures,
            result,
            types,
            blocks: Vec::new(),
            current: None,
            next_value: 0,
            locals: HashMap::new(),
            local_slots: HashMap::new(),
            loops: Vec::new(),
            cleanup_scopes: Vec::new(),
            exception_target: None,
        };
        let initial_locals = builder
            .parameters
            .iter()
            .map(|parameter| (parameter.binding, parameter.ty))
            .chain(
                builder
                    .captures
                    .iter()
                    .map(|capture| (capture.binding, capture.ty)),
            )
            .collect::<Vec<_>>();
        for (binding, ty) in initial_locals {
            builder.ensure_local(binding, ty);
        }
        let entry = builder.new_block()?;
        builder.current = Some(entry);
        Ok(builder)
    }

    fn ensure_local(&mut self, binding: LocalBindingId, ty: TypeId) -> LocalSlotId {
        self.locals.insert(binding, ty);
        let next_slot = LocalSlotId(self.local_slots.len());
        *self.local_slots.entry(binding).or_insert(next_slot)
    }

    fn local_slot(&self, binding: LocalBindingId) -> Result<LocalSlotId, CfgLoweringError> {
        self.local_slots
            .get(&binding)
            .copied()
            .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
    }

    fn prepare_projected_place(
        &mut self,
        span: Span,
        place: &TypedPlacePath,
    ) -> Result<(LoweredPlaceRoot, CfgValue, Vec<LoweredPlaceProjection>), CfgLoweringError> {
        let root = match place.root {
            TypedPlaceRoot::Local(binding) => {
                let root_type = self
                    .locals
                    .get(&binding)
                    .copied()
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                if root_type != place.root_type {
                    return Err(CfgLoweringError::InvalidCheckedControlFlow);
                }
                LoweredPlaceRoot::Local(self.local_slot(binding)?)
            }
            TypedPlaceRoot::Global(declaration) => LoweredPlaceRoot::Global(declaration),
        };
        // Evaluate each dynamic index once, in source order, before reading the
        // path. This matches checked Place construction and preserves side effects.
        let mut projections = Vec::with_capacity(place.projections.len());
        for projection in &place.projections {
            projections.push(match projection {
                TypedPlaceProjection::ArrayIndex {
                    index,
                    owner_type,
                    value_type,
                } => LoweredPlaceProjection::ArrayIndex {
                    receiver: None,
                    index: self.expression(index)?,
                    owner_type: *owner_type,
                    value_type: *value_type,
                },
                TypedPlaceProjection::StructField {
                    name,
                    field_index,
                    owner_type,
                    value_type,
                } => LoweredPlaceProjection::StructField {
                    receiver: None,
                    name: name.clone(),
                    field_index: *field_index,
                    owner_type: *owner_type,
                    value_type: *value_type,
                },
            });
        }
        let value = self.load_projected_root(span, root, place.root_type)?;
        Ok((root, value, projections))
    }

    fn load_projected_root(
        &mut self,
        span: Span,
        root: LoweredPlaceRoot,
        root_type: TypeId,
    ) -> Result<CfgValue, CfgLoweringError> {
        let kind = match root {
            LoweredPlaceRoot::Local(slot) => CfgInstructionKind::LoadLocal(slot),
            LoweredPlaceRoot::Global(declaration) => CfgInstructionKind::LoadResolved(
                ResolvedValue::Module(ModuleBinding::Declaration(declaration)),
            ),
        };
        self.emit(span, Some(root_type), kind)?
            .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
    }

    fn read_projected_place(
        &mut self,
        span: Span,
        root: CfgValue,
        projections: &mut [LoweredPlaceProjection],
        count: usize,
    ) -> Result<CfgValue, CfgLoweringError> {
        if count > projections.len() {
            return Err(CfgLoweringError::InvalidCheckedControlFlow);
        }
        let mut receiver = root;
        for projection in projections.iter_mut().take(count) {
            let parent = receiver;
            receiver = match projection {
                LoweredPlaceProjection::ArrayIndex {
                    receiver: parent_slot,
                    index,
                    value_type,
                    ..
                } => {
                    *parent_slot = Some(parent);
                    self.emit(
                        span,
                        Some(*value_type),
                        CfgInstructionKind::Index {
                            receiver: parent,
                            index: *index,
                        },
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?
                }
                LoweredPlaceProjection::StructField {
                    receiver: parent_slot,
                    name,
                    field_index,
                    value_type,
                    ..
                } => {
                    *parent_slot = Some(parent);
                    self.emit(
                        span,
                        Some(*value_type),
                        CfgInstructionKind::StructField {
                            receiver: parent,
                            name: name.clone(),
                            field_index: *field_index,
                        },
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?
                }
            };
        }
        if let Some(projection) = projections.get_mut(count) {
            match projection {
                LoweredPlaceProjection::ArrayIndex {
                    receiver: parent, ..
                }
                | LoweredPlaceProjection::StructField {
                    receiver: parent, ..
                } => {
                    *parent = Some(receiver);
                }
            }
        }
        Ok(receiver)
    }

    fn commit_projected_place(
        &mut self,
        span: Span,
        root: LoweredPlaceRoot,
        projections: &[LoweredPlaceProjection],
        mut value: CfgValue,
    ) -> Result<(), CfgLoweringError> {
        for projection in projections.iter().rev() {
            value = match projection {
                LoweredPlaceProjection::ArrayIndex {
                    receiver,
                    index,
                    owner_type,
                    ..
                } => self
                    .emit(
                        span,
                        Some(*owner_type),
                        CfgInstructionKind::ArrayReplace {
                            receiver: receiver
                                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?,
                            index: *index,
                            value,
                        },
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?,
                LoweredPlaceProjection::StructField {
                    receiver,
                    name,
                    field_index,
                    owner_type,
                    value_type,
                } => self
                    .emit(
                        span,
                        Some(*owner_type),
                        CfgInstructionKind::StructReplace {
                            receiver: receiver
                                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?,
                            name: name.clone(),
                            field_index: *field_index,
                            field_type: *value_type,
                            value,
                        },
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?,
            };
        }
        let store = match root {
            LoweredPlaceRoot::Local(slot) => CfgInstructionKind::StoreLocal { slot, value },
            LoweredPlaceRoot::Global(declaration) => {
                CfgInstructionKind::StoreGlobal { declaration, value }
            }
        };
        self.emit(span, None, store)?;
        Ok(())
    }

    fn new_block(&mut self) -> Result<CfgBlockId, CfgLoweringError> {
        let id = CfgBlockId(self.blocks.len());
        self.blocks
            .len()
            .checked_add(1)
            .ok_or(CfgLoweringError::BlockIndexExhausted)?;
        self.blocks.push(BuildingBlock {
            exception_target: self.exception_target,
            ..BuildingBlock::default()
        });
        Ok(id)
    }

    fn new_value(&mut self, ty: TypeId) -> Result<CfgValue, CfgLoweringError> {
        let id = CfgValueId(self.next_value);
        self.next_value = self
            .next_value
            .checked_add(1)
            .ok_or(CfgLoweringError::ValueIndexExhausted)?;
        Ok(CfgValue { id, ty })
    }

    fn emit(
        &mut self,
        source: Span,
        result_type: Option<TypeId>,
        kind: CfgInstructionKind,
    ) -> Result<Option<CfgValue>, CfgLoweringError> {
        let block = self.current.ok_or(CfgLoweringError::NoOpenBlock)?;
        if self.blocks[block.0].terminator.is_some() {
            return Err(CfgLoweringError::BlockAlreadyTerminated);
        }
        let split = self.exception_target.is_some() && matches!(kind,
            CfgInstructionKind::Call { .. } | CfgInstructionKind::InterfaceCall { .. }
            | CfgInstructionKind::ResumeValue);
        let result = result_type.map(|ty| self.new_value(ty)).transpose()?;
        self.blocks[block.0].instructions.push(CfgInstruction {
            source,
            result,
            kind,
        });
        if split {
            let successor = self.new_block()?;
            self.terminate(CfgTerminator::Jump(successor))?;
            self.current = Some(successor);
        }
        Ok(result)
    }

    fn terminate(&mut self, terminator: CfgTerminator) -> Result<(), CfgLoweringError> {
        let block = self.current.ok_or(CfgLoweringError::NoOpenBlock)?;
        if self.blocks[block.0]
            .terminator
            .replace(terminator)
            .is_some()
        {
            return Err(CfgLoweringError::BlockAlreadyTerminated);
        }
        self.current = None;
        Ok(())
    }

    fn jump_from(&mut self, block: CfgBlockId, target: CfgBlockId) -> Result<(), CfgLoweringError> {
        self.current = Some(block);
        self.terminate(CfgTerminator::Jump(target))
    }

    fn block(&mut self, block: &TypedBlock) -> Result<(), CfgLoweringError> {
        self.cleanup_scopes.push(Vec::new());
        for statement in &block.statements {
            if self.current.is_none() {
                break;
            }
            self.statement(statement)?;
        }
        if self.current.is_some() {
            self.run_cleanup_scope(self.cleanup_scopes.len() - 1)?;
        }
        self.cleanup_scopes
            .pop()
            .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
        Ok(())
    }

    fn run_cleanup_scope(&mut self, scope: usize) -> Result<(), CfgLoweringError> {
        loop {
            if self.current.is_none() {
                break;
            }
            let cleanup = self
                .cleanup_scopes
                .get_mut(scope)
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?
                .pop();
            let Some(cleanup) = cleanup else {
                break;
            };
            self.block(&cleanup)?;
        }
        Ok(())
    }

    fn run_cleanups_to(&mut self, scope_depth: usize) -> Result<(), CfgLoweringError> {
        if scope_depth > self.cleanup_scopes.len() {
            return Err(CfgLoweringError::InvalidCheckedControlFlow);
        }
        let registered = self.cleanup_scopes.clone();
        let result = (|| {
            for scope in (scope_depth..self.cleanup_scopes.len()).rev() {
                self.run_cleanup_scope(scope)?;
                if self.current.is_none() {
                    break;
                }
            }
            Ok(())
        })();
        self.cleanup_scopes = registered;
        result
    }

    fn statement(&mut self, statement: &TypedStmt) -> Result<(), CfgLoweringError> {
        match &statement.kind {
            TypedStmtKind::Block(block) => self.block(block),
            TypedStmtKind::Variable {
                binding,
                ty,
                initializer,
                ..
            } => {
                self.ensure_local(*binding, *ty);
                if let Some(initializer) = initializer {
                    let value = self.expression(initializer)?;
                    self.emit(
                        statement.span,
                        None,
                        CfgInstructionKind::StoreLocal {
                            slot: self.local_slot(*binding)?,
                            value,
                        },
                    )?;
                }
                Ok(())
            }
            TypedStmtKind::Expression(expression) => {
                self.expression(expression)?;
                Ok(())
            }
            TypedStmtKind::If {
                binding,
                condition,
                then_branch,
                else_branch,
            } => self.if_statement(*binding, condition, then_branch, else_branch.as_deref()),
            TypedStmtKind::While { condition, body } => self.while_statement(condition, body),
            TypedStmtKind::For {
                initializer,
                condition,
                update,
                body,
            } => self.for_statement(
                initializer.as_deref(),
                condition.as_ref(),
                update.as_ref(),
                body,
            ),
            TypedStmtKind::ForRange { binding, start, end, inclusive, body } =>
                self.for_range_statement(*binding, start, end, *inclusive, body),
            TypedStmtKind::ForEach {
                binding,
                iterable,
                element_type,
                body,
            } => self.for_each_array_statement(*binding, iterable, *element_type, body),
            TypedStmtKind::Match {
                value,
                declaration,
                arms,
            } => self.emit_match(value, *declaration, arms, statement.span, Self::block),
            TypedStmtKind::Return(value) => {
                let value = value
                    .as_ref()
                    .map(|expression| self.expression(expression))
                    .transpose()?;
                self.run_cleanups_to(0)?;
                if self.current.is_some() {
                    self.terminate(CfgTerminator::Return(value))?;
                }
                Ok(())
            }
            TypedStmtKind::Try { body, catches } => self.try_statement(body, catches),
            TypedStmtKind::Throw(expression) => {
                let value = self.expression(expression)?;
                self.run_cleanups_to(0)?;
                if self.current.is_some() {
                    self.terminate(CfgTerminator::Failure(value))?;
                }
                Ok(())
            }
            TypedStmtKind::Defer(block) => {
                if self.exception_target.is_some() {
                    return Err(CfgLoweringError::UnsupportedCheckedForm);
                }
                self.cleanup_scopes
                    .last_mut()
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?
                    .push(block.clone());
                Ok(())
            }
            TypedStmtKind::Break => {
                let targets = self
                    .loops
                    .last()
                    .copied()
                    .ok_or(CfgLoweringError::InvalidLoopControl)?;
                self.run_cleanups_to(targets.cleanup_scope_depth)?;
                if self.current.is_some() {
                    self.terminate(CfgTerminator::Jump(targets.break_target))?;
                }
                Ok(())
            }
            TypedStmtKind::Continue => {
                let targets = self
                    .loops
                    .last()
                    .copied()
                    .ok_or(CfgLoweringError::InvalidLoopControl)?;
                self.run_cleanups_to(targets.cleanup_scope_depth)?;
                if self.current.is_some() {
                    self.terminate(CfgTerminator::Jump(targets.continue_target))?;
                }
                Ok(())
            }
        }
    }

    fn if_statement(
        &mut self,
        binding: Option<(LocalBindingId, TypeId)>,
        condition: &TypedExpr,
        then_branch: &TypedBlock,
        else_branch: Option<&TypedStmt>,
    ) -> Result<(), CfgLoweringError> {
        let input = self.expression(condition)?;
        let then_block = self.new_block()?;
        let else_block = self.new_block()?;
        let merge_block = self.new_block()?;
        if binding.is_some() {
            let is_null = self.optional_is_null(input, condition.span)?;
            self.terminate(CfgTerminator::Branch {
                condition: is_null,
                if_true: else_block,
                if_false: then_block,
            })?;
        } else {
            self.terminate(CfgTerminator::Branch {
                condition: input,
                if_true: then_block,
                if_false: else_block,
            })?;
        }

        self.current = Some(then_block);
        if let Some((local, ty)) = binding {
            self.ensure_local(local, ty);
            let value = if input.ty == ty {
                input
            } else {
                self.emit(condition.span, Some(ty), CfgInstructionKind::OptionalUnwrap(input))?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?
            };
            self.emit(condition.span, None, CfgInstructionKind::StoreLocal {
                slot: self.local_slot(local)?,
                value,
            })?;
        }
        self.block(then_branch)?;
        let mut reaches_merge = false;
        if let Some(from) = self.current {
            self.jump_from(from, merge_block)?;
            reaches_merge = true;
        }

        self.current = Some(else_block);
        if let Some(else_branch) = else_branch {
            self.statement(else_branch)?;
        }
        if let Some(from) = self.current {
            self.jump_from(from, merge_block)?;
            reaches_merge = true;
        }

        if reaches_merge {
            self.current = Some(merge_block);
        } else {
            self.blocks[merge_block.0].terminator = Some(CfgTerminator::Unreachable);
            self.current = None;
        }
        Ok(())
    }

    fn while_statement(
        &mut self,
        condition: &TypedExpr,
        body: &TypedBlock,
    ) -> Result<(), CfgLoweringError> {
        let header = self.new_block()?;
        let body_id = self.new_block()?;
        let exit = self.new_block()?;
        self.terminate(CfgTerminator::Jump(header))?;

        self.current = Some(header);
        let condition = self.expression(condition)?;
        self.terminate(CfgTerminator::Branch {
            condition,
            if_true: body_id,
            if_false: exit,
        })?;

        self.current = Some(body_id);
        self.loops.push(LoopTargets {
            break_target: exit,
            continue_target: header,
            cleanup_scope_depth: self.cleanup_scopes.len(),
        });
        self.block(body)?;
        self.loops.pop();
        if let Some(from) = self.current {
            self.jump_from(from, header)?;
        }
        self.current = Some(exit);
        Ok(())
    }

    fn for_statement(
        &mut self,
        initializer: Option<&TypedStmt>,
        condition: Option<&TypedExpr>,
        update: Option<&TypedExpr>,
        body: &TypedBlock,
    ) -> Result<(), CfgLoweringError> {
        if let Some(initializer) = initializer {
            self.statement(initializer)?;
        }
        if self.current.is_none() {
            return Ok(());
        }

        let header = self.new_block()?;
        let body_id = self.new_block()?;
        let update_id = self.new_block()?;
        let exit = self.new_block()?;
        self.terminate(CfgTerminator::Jump(header))?;

        self.current = Some(header);
        if let Some(condition) = condition {
            let condition = self.expression(condition)?;
            self.terminate(CfgTerminator::Branch {
                condition,
                if_true: body_id,
                if_false: exit,
            })?;
        } else {
            self.terminate(CfgTerminator::Jump(body_id))?;
        }

        self.current = Some(body_id);
        self.loops.push(LoopTargets {
            break_target: exit,
            continue_target: update_id,
            cleanup_scope_depth: self.cleanup_scopes.len(),
        });
        self.block(body)?;
        self.loops.pop();
        if let Some(from) = self.current {
            self.jump_from(from, update_id)?;
        }

        self.current = Some(update_id);
        if let Some(update) = update {
            self.expression(update)?;
        }
        self.terminate(CfgTerminator::Jump(header))?;
        self.current = Some(exit);
        Ok(())
    }

    fn default_parameter(
        &mut self,
        binding: LocalBindingId,
        default: &TypedExpr,
    ) -> Result<(), CfgLoweringError> {
        let slot = self.local_slot(binding)?;
        let boolean = self.types.builtin(BuiltinType::Bool).ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
        let initialized = self.emit(default.span, Some(boolean), CfgInstructionKind::LocalInitialized(slot))?
            .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
        let initialize = self.new_block()?;
        let next = self.new_block()?;
        self.terminate(CfgTerminator::Branch { condition: initialized, if_true: next, if_false: initialize })?;
        self.current = Some(initialize);
        let value = self.expression(default)?;
        self.emit(default.span, None, CfgInstructionKind::StoreLocal { slot, value })?;
        self.terminate(CfgTerminator::Jump(next))?;
        self.current = Some(next);
        Ok(())
    }

    fn try_statement(
        &mut self,
        body: &TypedBlock,
        catches: &[crate::typed_hir::TypedCatch],
    ) -> Result<(), CfgLoweringError> {
        if self.cleanup_scopes.iter().any(|scope| !scope.is_empty()) {
            return Err(CfgLoweringError::UnsupportedCheckedForm);
        }
        let handler = self.new_block()?;
        let exit = self.new_block()?;
        let previous = self.exception_target.replace(handler);
        let entry = self.new_block()?;
        self.terminate(CfgTerminator::Jump(entry))?;
        self.current = Some(entry);
        self.block(body)?;
        self.exception_target = previous;
        let mut falls_through = false;
        if let Some(end) = self.current {
            self.jump_from(end, exit)?;
            falls_through = true;
        }

        let mut arms = Vec::with_capacity(catches.len());
        for catch in catches {
            let target = self.new_block()?;
            let binding = catch.binding.map(|(binding, ty)| self.ensure_local(binding, ty));
            arms.push(CfgCatch { filter: catch.filter, binding, target });
            self.current = Some(target);
            self.block(&catch.body)?;
            if let Some(end) = self.current {
                self.jump_from(end, exit)?;
                falls_through = true;
            }
        }
        self.current = Some(handler);
        self.terminate(CfgTerminator::Catch(arms))?;
        self.current = falls_through.then_some(exit);
        Ok(())
    }

    fn for_range_statement(
        &mut self,
        binding: LocalBindingId,
        start: &TypedExpr,
        end: &TypedExpr,
        inclusive: bool,
        body: &TypedBlock,
    ) -> Result<(), CfgLoweringError> {
        let start = self.expression(start)?;
        let end = self.expression(end)?;
        let span = body.span;
        let int = self.types.builtin(BuiltinType::Int).ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
        let boolean = self.types.builtin(BuiltinType::Bool).ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
        let slot = self.ensure_local(binding, int);
        self.emit(span, None, CfgInstructionKind::StoreLocal { slot, value: start })?;
        let one = self.emit(span, Some(int), CfgInstructionKind::Literal(CfgLiteral::Integer("1".to_owned())))?
            .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
        let header = self.new_block()?;
        let body_id = self.new_block()?;
        let latch = self.new_block()?;
        let exit = self.new_block()?;
        self.terminate(CfgTerminator::Jump(header))?;

        self.current = Some(header);
        let index = self.emit(span, Some(int), CfgInstructionKind::LoadLocal(slot))?
            .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
        let condition = self.emit(span, Some(boolean), CfgInstructionKind::Binary {
            operator: if inclusive { "<=" } else { "<" }.to_owned(),
            left: index,
            right: end,
        })?.ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
        self.terminate(CfgTerminator::Branch { condition, if_true: body_id, if_false: exit })?;

        self.current = Some(body_id);
        self.loops.push(LoopTargets {
            break_target: exit,
            continue_target: latch,
            cleanup_scope_depth: self.cleanup_scopes.len(),
        });
        self.block(body)?;
        self.loops.pop();
        if let Some(from) = self.current {
            self.jump_from(from, latch)?;
        }

        self.current = Some(latch);
        if inclusive {
            let increment = self.new_block()?;
            let at_end = self.emit(span, Some(boolean), CfgInstructionKind::Binary {
                operator: "==".to_owned(),
                left: index,
                right: end,
            })?.ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
            self.terminate(CfgTerminator::Branch { condition: at_end, if_true: exit, if_false: increment })?;
            self.current = Some(increment);
        }
        let next = self.emit(span, Some(int), CfgInstructionKind::Binary {
            operator: "+".to_owned(),
            left: index,
            right: one,
        })?.ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
        self.emit(span, None, CfgInstructionKind::StoreLocal { slot, value: next })?;
        self.terminate(CfgTerminator::Jump(header))?;
        self.current = Some(exit);
        Ok(())
    }

    fn for_each_array_statement(
        &mut self,
        binding: LocalBindingId,
        iterable: &TypedExpr,
        element_type: TypeId,
        body: &TypedBlock,
    ) -> Result<(), CfgLoweringError> {
        let iterable_value = self.expression(iterable)?;
        self.ensure_local(binding, element_type);
        let header = self.new_block()?;
        let body_id = self.new_block()?;
        let exit = self.new_block()?;
        self.emit(body.span, None, CfgInstructionKind::ClearArrayIteration(header))?;
        self.terminate(CfgTerminator::Jump(header))?;

        self.current = Some(header);
        self.terminate(CfgTerminator::ForEachArray {
            iterable: iterable_value,
            slot: self.local_slot(binding)?,
            body: body_id,
            exit,
        })?;

        self.current = Some(body_id);
        self.loops.push(LoopTargets {
            break_target: exit,
            continue_target: header,
            cleanup_scope_depth: self.cleanup_scopes.len(),
        });
        self.block(body)?;
        self.loops.pop();
        if let Some(from) = self.current {
            self.jump_from(from, header)?;
        }
        self.current = Some(exit);
        self.emit(
            body.span,
            None,
            CfgInstructionKind::ClearArrayIteration(header),
        )?;
        Ok(())
    }

    fn emit_match<T>(
        &mut self,
        value: &TypedExpr,
        declaration: DeclarationId,
        arms: &[crate::typed_hir::TypedMatchArm<T>],
        span: Span,
        mut emit_arm: impl FnMut(&mut Self, &T) -> Result<(), CfgLoweringError>,
    ) -> Result<(), CfgLoweringError> {
        let value = self.expression(value)?;
        let exit = self.new_block()?;
        let mut variant_targets = Vec::new();
        let mut wildcard = None;
        let mut arm_blocks = Vec::with_capacity(arms.len());
        for arm in arms {
            let block = self.new_block()?;
            match &arm.pattern {
                crate::typed_hir::TypedMatchPattern::Wildcard => wildcard = Some(block),
                crate::typed_hir::TypedMatchPattern::EnumVariant { variant_index, .. } => {
                    if variant_targets
                        .iter()
                        .any(|(seen, _)| seen == variant_index)
                    {
                        return Err(CfgLoweringError::InvalidCheckedControlFlow);
                    }
                    variant_targets.push((*variant_index, block));
                }
            }
            arm_blocks.push(block);
        }
        let mut targets = variant_targets
            .iter()
            .map(|(variant, _)| *variant)
            .max()
            .and_then(|last| last.checked_add(1))
            .map_or_else(Vec::new, |count| vec![None; count]);
        for (variant, block) in variant_targets {
            targets[variant] = Some(block);
        }
        self.terminate(CfgTerminator::EnumMatch {
            value,
            declaration,
            targets,
            wildcard,
        })?;
        let mut reaches_exit = false;
        for (arm, block) in arms.iter().zip(arm_blocks) {
            self.current = Some(block);
            if let crate::typed_hir::TypedMatchPattern::EnumVariant {
                variant_index,
                payload,
            } = &arm.pattern
            {
                for (payload_index, binding) in payload.iter().enumerate() {
                    let Some(binding) = binding else {
                        continue;
                    };
                    self.ensure_local(binding.binding, binding.ty);
                    let payload_value = self
                        .emit(
                            span,
                            Some(binding.ty),
                            CfgInstructionKind::EnumPayload {
                                value,
                                declaration,
                                variant_index: *variant_index,
                                payload_index,
                            },
                        )?
                        .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                    self.emit(
                        span,
                        None,
                        CfgInstructionKind::StoreLocal {
                            slot: self.local_slot(binding.binding)?,
                            value: payload_value,
                        },
                    )?;
                }
            }
            emit_arm(self, &arm.body)?;
            if let Some(from) = self.current {
                self.jump_from(from, exit)?;
                reaches_exit = true;
            }
        }
        if reaches_exit {
            self.current = Some(exit);
        } else {
            self.blocks[exit.0].terminator = Some(CfgTerminator::Unreachable);
            self.current = None;
        }
        Ok(())
    }

    fn expression(&mut self, expression: &TypedExpr) -> Result<CfgValue, CfgLoweringError> {
        match &expression.kind {
            TypedExprKind::ResolvedValue(ResolvedValue::Local(binding)) => {
                self.ensure_local(*binding, expression.ty);
                self.emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::LoadLocal(self.local_slot(*binding)?),
                )?
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::ResolvedValue(value) => self
                .emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::LoadResolved(*value),
                )?
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow),
            TypedExprKind::Group(inner) => self.expression(inner),
            TypedExprKind::OptionalUnwrap(inner) => {
                let value = self.expression(inner)?;
                self.emit(expression.span, Some(expression.ty), CfgInstructionKind::OptionalUnwrap(value))?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::OptionalWrap(inner) => {
                let value = self.expression(inner)?;
                self.emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::OptionalWrap(value),
                )?
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::IntegerLiteral(value) => {
                self.literal(expression, CfgLiteral::Integer(value.clone()))
            }
            TypedExprKind::FloatLiteral(value) => {
                self.literal(expression, CfgLiteral::Float(value.clone()))
            }
            TypedExprKind::StringLiteral(value) => {
                self.literal(expression, CfgLiteral::String(Arc::from(value.as_str())))
            }
            TypedExprKind::BooleanLiteral(value) => {
                self.literal(expression, CfgLiteral::Boolean(*value))
            }
            TypedExprKind::NullLiteral => self.literal(expression, CfgLiteral::Null),
            TypedExprKind::UndefinedLiteral => self.literal(expression, CfgLiteral::Undefined),
            TypedExprKind::Template(parts) => {
                let mut lowered = Vec::with_capacity(parts.len());
                for part in parts {
                    lowered.push(match part {
                        TypedTemplatePart::Text(span) => CfgTemplatePart::Text(*span),
                        TypedTemplatePart::Expression(expression) => {
                            CfgTemplatePart::Value(self.expression(expression)?)
                        }
                    });
                }
                self.emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::Template(lowered),
                )?
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::Array(elements) => {
                let values = elements
                    .iter()
                    .map(|element| self.expression(element))
                    .collect::<Result<_, _>>()?;
                self.emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::MakeArray(values),
                )?
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::Object(properties) => {
                let values = properties
                    .iter()
                    .map(|(name, expression)| Ok((name.clone(), self.expression(expression)?)))
                    .collect::<Result<_, CfgLoweringError>>()?;
                self.emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::MakeObject(values),
                )?
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::MakeStruct {
                declaration,
                fields,
            } => {
                let values = fields
                    .iter()
                    .map(|(name, field_index, value)| {
                        Ok((name.clone(), *field_index, self.expression(value)?))
                    })
                    .collect::<Result<_, CfgLoweringError>>()?;
                self.emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::MakeStruct {
                        declaration: *declaration,
                        fields: values,
                    },
                )?
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::Unary { operator, operand } => {
                if operator == "-"
                    && let TypedExprKind::IntegerLiteral(source) = &operand.kind
                    && crate::constant_analysis::parse_integer_source(source) == Some(1_u64 << 63)
                {
                    return self.literal(expression, CfgLiteral::Integer(i64::MIN.to_string()));
                }
                let operand = self.expression(operand)?;
                self.emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::Unary {
                        operator: operator.clone(),
                        operand,
                    },
                )?
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::Binary {
                operator,
                left,
                right,
            } if operator == "&&" || operator == "||" => {
                self.short_circuit(expression, operator, left, right)
            }
            TypedExprKind::Binary {
                operator,
                left,
                right,
            } if operator == "??" => self.coalesce(expression, left, right),
            TypedExprKind::Binary {
                operator,
                left,
                right,
            } => {
                let left = self.expression(left)?;
                let right = self.expression(right)?;
                self.emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::Binary {
                        operator: operator.clone(),
                        left,
                        right,
                    },
                )?
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::Assign {
                operator,
                binding,
                value,
            } => {
                self.ensure_local(*binding, expression.ty);
                let rhs = self.expression(value)?;
                let value = if operator == "=" {
                    rhs
                } else {
                    let binary_operator = match operator.as_str() {
                        "+=" => "+",
                        "-=" => "-",
                        "*=" => "*",
                        "/=" => "/",
                        "%=" => "%",
                        _ => return Err(CfgLoweringError::UnsupportedCheckedForm),
                    };
                    let slot = self.local_slot(*binding)?;
                    let lhs = self
                        .emit(
                            expression.span,
                            Some(expression.ty),
                            CfgInstructionKind::LoadLocal(slot),
                        )?
                        .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                    self.emit(
                        expression.span,
                        Some(expression.ty),
                        CfgInstructionKind::Binary {
                            operator: binary_operator.to_owned(),
                            left: lhs,
                            right: rhs,
                        },
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?
                };
                self.emit(
                    expression.span,
                    None,
                    CfgInstructionKind::StoreLocal {
                        slot: self.local_slot(*binding)?,
                        value,
                    },
                )?;
                Ok(value)
            }
            TypedExprKind::GlobalAssign {
                declaration,
                operator,
                value,
            } => {
                let rhs = self.expression(value)?;
                let value = if operator == "=" {
                    rhs
                } else {
                    let binary_operator = match operator.as_str() {
                        "+=" => "+",
                        "-=" => "-",
                        "*=" => "*",
                        "/=" => "/",
                        "%=" => "%",
                        _ => return Err(CfgLoweringError::UnsupportedCheckedForm),
                    };
                    let lhs = self
                        .emit(
                            expression.span,
                            Some(expression.ty),
                            CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                                ModuleBinding::Declaration(*declaration),
                            )),
                        )?
                        .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                    self.emit(
                        expression.span,
                        Some(expression.ty),
                        CfgInstructionKind::Binary {
                            operator: binary_operator.to_owned(),
                            left: lhs,
                            right: rhs,
                        },
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?
                };
                self.emit(
                    expression.span,
                    None,
                    CfgInstructionKind::StoreGlobal {
                        declaration: *declaration,
                        value,
                    },
                )?;
                Ok(value)
            }
            TypedExprKind::PostfixUpdate { binding, operator } => {
                self.ensure_local(*binding, expression.ty);
                let slot = self.local_slot(*binding)?;
                let previous = self
                    .emit(
                        expression.span,
                        Some(expression.ty),
                        CfgInstructionKind::LoadLocal(slot),
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                let one = self
                    .emit(
                        expression.span,
                        Some(expression.ty),
                        CfgInstructionKind::Literal(match self.types.get(expression.ty) {
                            Ok(TypeKind::Builtin(BuiltinType::Int)) => {
                                CfgLiteral::Integer("1".to_owned())
                            }
                            Ok(TypeKind::Builtin(BuiltinType::Float)) => {
                                CfgLiteral::Float("1.0".to_owned())
                            }
                            _ => return Err(CfgLoweringError::UnsupportedCheckedForm),
                        }),
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                let binary_operator = match operator.as_str() {
                    "++" => "+",
                    "--" => "-",
                    _ => return Err(CfgLoweringError::UnsupportedCheckedForm),
                };
                let updated = self
                    .emit(
                        expression.span,
                        Some(expression.ty),
                        CfgInstructionKind::Binary {
                            operator: binary_operator.to_owned(),
                            left: previous,
                            right: one,
                        },
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                self.emit(
                    expression.span,
                    None,
                    CfgInstructionKind::StoreLocal {
                        slot,
                        value: updated,
                    },
                )?;
                Ok(previous)
            }
            TypedExprKind::ArrayPostfixUpdate {
                binding,
                index,
                operator,
            } => {
                let array_type = self
                    .locals
                    .get(binding)
                    .copied()
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                let slot = self.local_slot(*binding)?;
                let index = self.expression(index)?;
                let array = self
                    .emit(
                        expression.span,
                        Some(array_type),
                        CfgInstructionKind::LoadLocal(slot),
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                let previous = self
                    .emit(
                        expression.span,
                        Some(expression.ty),
                        CfgInstructionKind::Index {
                            receiver: array,
                            index,
                        },
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                let one = self
                    .emit(
                        expression.span,
                        Some(expression.ty),
                        CfgInstructionKind::Literal(match self.types.get(expression.ty) {
                            Ok(TypeKind::Builtin(BuiltinType::Int)) => {
                                CfgLiteral::Integer("1".to_owned())
                            }
                            Ok(TypeKind::Builtin(BuiltinType::Float)) => {
                                CfgLiteral::Float("1.0".to_owned())
                            }
                            _ => return Err(CfgLoweringError::UnsupportedCheckedForm),
                        }),
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                let binary_operator = match operator.as_str() {
                    "++" => "+",
                    "--" => "-",
                    _ => return Err(CfgLoweringError::UnsupportedCheckedForm),
                };
                let updated = self
                    .emit(
                        expression.span,
                        Some(expression.ty),
                        CfgInstructionKind::Binary {
                            operator: binary_operator.to_owned(),
                            left: previous,
                            right: one,
                        },
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                self.emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::ArraySet {
                        slot,
                        index,
                        value: updated,
                    },
                )?;
                Ok(previous)
            }
            TypedExprKind::StructPostfixUpdate {
                binding,
                name,
                field_index,
                operator,
            } => {
                let struct_type = self
                    .locals
                    .get(binding)
                    .copied()
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                let slot = self.local_slot(*binding)?;
                let receiver = self
                    .emit(
                        expression.span,
                        Some(struct_type),
                        CfgInstructionKind::LoadLocal(slot),
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                let previous = self
                    .emit(
                        expression.span,
                        Some(expression.ty),
                        CfgInstructionKind::StructField {
                            receiver,
                            name: name.clone(),
                            field_index: *field_index,
                        },
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                let one = self
                    .emit(
                        expression.span,
                        Some(expression.ty),
                        CfgInstructionKind::Literal(match self.types.get(expression.ty) {
                            Ok(TypeKind::Builtin(BuiltinType::Int)) => {
                                CfgLiteral::Integer("1".to_owned())
                            }
                            Ok(TypeKind::Builtin(BuiltinType::Float)) => {
                                CfgLiteral::Float("1.0".to_owned())
                            }
                            _ => return Err(CfgLoweringError::UnsupportedCheckedForm),
                        }),
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                let binary_operator = match operator.as_str() {
                    "++" => "+",
                    "--" => "-",
                    _ => return Err(CfgLoweringError::UnsupportedCheckedForm),
                };
                let updated = self
                    .emit(
                        expression.span,
                        Some(expression.ty),
                        CfgInstructionKind::Binary {
                            operator: binary_operator.to_owned(),
                            left: previous,
                            right: one,
                        },
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                self.emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::StructSet {
                        slot,
                        name: name.clone(),
                        field_index: *field_index,
                        value: updated,
                    },
                )?;
                Ok(previous)
            }
            TypedExprKind::ProjectedAssign {
                place,
                operator,
                value,
            } => {
                let (place_root, root, mut projections) =
                    self.prepare_projected_place(expression.span, place)?;
                let input = self.expression(value)?;
                // The right side may update a local root through a capture or
                // mutate a module root; reload the owner before committing.
                let root = self.load_projected_root(expression.span, place_root, root.ty)?;
                let updated = if operator == "=" {
                    // The right-hand side runs before projected loads, while
                    // the index expressions were evaluated during preparation.
                    input
                } else {
                    let binary_operator = match operator.as_str() {
                        "+=" => "+",
                        "-=" => "-",
                        "*=" => "*",
                        "/=" => "/",
                        "%=" => "%",
                        _ => return Err(CfgLoweringError::UnsupportedCheckedForm),
                    };
                    let projection_count = projections.len();
                    let current = self.read_projected_place(
                        expression.span,
                        root,
                        &mut projections,
                        projection_count,
                    )?;
                    self.emit(
                        expression.span,
                        Some(expression.ty),
                        CfgInstructionKind::Binary {
                            operator: binary_operator.to_owned(),
                            left: current,
                            right: input,
                        },
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?
                };
                if operator == "=" {
                    let receiver_count = projections
                        .len()
                        .checked_sub(1)
                        .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                    self.read_projected_place(
                        expression.span,
                        root,
                        &mut projections,
                        receiver_count,
                    )?;
                }
                self.commit_projected_place(expression.span, place_root, &projections, updated)?;
                Ok(updated)
            }
            TypedExprKind::ProjectedUpdate {
                place,
                operator,
                prefix,
            } => {
                let (place_root, root, mut projections) =
                    self.prepare_projected_place(expression.span, place)?;
                let projection_count = projections.len();
                let previous = self.read_projected_place(
                    expression.span,
                    root,
                    &mut projections,
                    projection_count,
                )?;
                let one = self
                    .emit(
                        expression.span,
                        Some(expression.ty),
                        CfgInstructionKind::Literal(match self.types.get(expression.ty) {
                            Ok(TypeKind::Builtin(BuiltinType::Int)) => {
                                CfgLiteral::Integer("1".to_owned())
                            }
                            Ok(TypeKind::Builtin(BuiltinType::Float)) => {
                                CfgLiteral::Float("1.0".to_owned())
                            }
                            _ => return Err(CfgLoweringError::UnsupportedCheckedForm),
                        }),
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                let binary_operator = match operator.as_str() {
                    "++" => "+",
                    "--" => "-",
                    _ => return Err(CfgLoweringError::UnsupportedCheckedForm),
                };
                let updated = self
                    .emit(
                        expression.span,
                        Some(expression.ty),
                        CfgInstructionKind::Binary {
                            operator: binary_operator.to_owned(),
                            left: previous,
                            right: one,
                        },
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                self.commit_projected_place(expression.span, place_root, &projections, updated)?;
                Ok(if *prefix { updated } else { previous })
            }
            TypedExprKind::ArrayAppend { binding, value } => {
                let value = self.expression(value)?;
                self.emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::ArrayAppend {
                        slot: self.local_slot(*binding)?,
                        value,
                    },
                )?
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::ArraySet {
                binding,
                operator,
                index,
                value,
            } => {
                let value = self.expression(value)?;
                let index = self.expression(index)?;
                let slot = self.local_slot(*binding)?;
                let value = if operator == "=" {
                    value
                } else {
                    let binary_operator = match operator.as_str() {
                        "+=" => "+",
                        "-=" => "-",
                        "*=" => "*",
                        "/=" => "/",
                        "%=" => "%",
                        _ => return Err(CfgLoweringError::UnsupportedCheckedForm),
                    };
                    let array_type = self
                        .locals
                        .get(binding)
                        .copied()
                        .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                    let array = self
                        .emit(
                            expression.span,
                            Some(array_type),
                            CfgInstructionKind::LoadLocal(slot),
                        )?
                        .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                    let current = self
                        .emit(
                            expression.span,
                            Some(expression.ty),
                            CfgInstructionKind::Index {
                                receiver: array,
                                index,
                            },
                        )?
                        .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                    self.emit(
                        expression.span,
                        Some(expression.ty),
                        CfgInstructionKind::Binary {
                            operator: binary_operator.to_owned(),
                            left: current,
                            right: value,
                        },
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?
                };
                self.emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::ArraySet { slot, index, value },
                )?
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::StructSet {
                binding,
                operator,
                name,
                field_index,
                value,
            } => {
                let value = self.expression(value)?;
                let slot = self.local_slot(*binding)?;
                let value = if operator == "=" {
                    value
                } else {
                    let binary_operator = match operator.as_str() {
                        "+=" => "+",
                        "-=" => "-",
                        "*=" => "*",
                        "/=" => "/",
                        "%=" => "%",
                        _ => return Err(CfgLoweringError::UnsupportedCheckedForm),
                    };
                    let struct_type = self
                        .locals
                        .get(binding)
                        .copied()
                        .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                    let receiver = self
                        .emit(
                            expression.span,
                            Some(struct_type),
                            CfgInstructionKind::LoadLocal(slot),
                        )?
                        .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                    let current = self
                        .emit(
                            expression.span,
                            Some(expression.ty),
                            CfgInstructionKind::StructField {
                                receiver,
                                name: name.clone(),
                                field_index: *field_index,
                            },
                        )?
                        .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                    self.emit(
                        expression.span,
                        Some(expression.ty),
                        CfgInstructionKind::Binary {
                            operator: binary_operator.to_owned(),
                            left: current,
                            right: value,
                        },
                    )?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?
                };
                self.emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::StructSet {
                        slot,
                        name: name.clone(),
                        field_index: *field_index,
                        value,
                    },
                )?
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::Call { callee, arguments } => {
                let callee = self.expression(callee)?;
                let arguments = arguments
                    .iter()
                    .map(|argument| {
                        self.expression(argument).map(|value| CfgCallArgument {
                            value,
                            transfer: false,
                        })
                    })
                    .collect::<Result<_, _>>()?;
                self.emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::Call { callee, arguments },
                )?
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::InterfaceCall { direct_method, interface, implementation_target, method, receiver, arguments } => {
                let receiver = self.expression(receiver)?;
                let arguments = arguments.iter().map(|argument| {
                    self.expression(argument).map(|value| CfgCallArgument { value, transfer: false })
                }).collect::<Result<_, _>>()?;
                self.emit(expression.span, Some(expression.ty), CfgInstructionKind::InterfaceCall {
                    direct_method: *direct_method, interface: *interface, implementation_target: *implementation_target, method: method.clone(), receiver, arguments,
                })?.ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::CheckedCast(value) => {
                let value = self.expression(value)?;
                self.emit(expression.span, Some(expression.ty), CfgInstructionKind::CheckedCast(value))?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::CallableNarrow(value) => {
                let value = self.expression(value)?;
                self.emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::CallableNarrow(value),
                )?
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::MakeClosure { code, captures } => self
                .emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::MakeClosure {
                        code: *code,
                        captures: captures
                            .iter()
                            .map(|capture| {
                                Ok(CfgCapture {
                                    slot: self.local_slot(capture.binding)?,
                                    mode: capture.mode,
                                    ty: capture.ty,
                                })
                            })
                            .collect::<Result<Vec<_>, CfgLoweringError>>()?,
                    },
                )?
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow),
            TypedExprKind::Index { receiver, index } => {
                let receiver = self.expression(receiver)?;
                let index = self.expression(index)?;
                self.emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::Index { receiver, index },
                )?
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::ArrayLength(receiver) => {
                let receiver = self.expression(receiver)?;
                self.emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::ArrayLength(receiver),
                )?
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::StructField {
                receiver,
                name,
                field_index,
            } => {
                let receiver = self.expression(receiver)?;
                self.emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::StructField {
                        receiver,
                        name: name.clone(),
                        field_index: *field_index,
                    },
                )?
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::Await(task) => {
                if !self.asynchronous {
                    return Err(CfgLoweringError::InvalidCheckedControlFlow);
                }
                let task = self.expression(task)?;
                let Ok(TypeKind::Task(result_type)) = self.types.get(task.ty) else {
                    return Err(CfgLoweringError::MissingTaskType);
                };
                if *result_type != expression.ty {
                    return Err(CfgLoweringError::MissingTaskType);
                }
                let resume = self.new_block()?;
                let cancel = self.new_block()?;
                self.terminate(CfgTerminator::Suspend {
                    task,
                    task_type: task.ty,
                    result_type: expression.ty,
                    resume,
                    cancel,
                })?;
                self.current = Some(cancel);
                self.run_cleanups_to(0)?;
                if self.current.is_some() {
                    self.terminate(CfgTerminator::Cancelled)?;
                }
                self.current = Some(resume);
                self.emit(
                    expression.span,
                    Some(expression.ty),
                    CfgInstructionKind::ResumeValue,
                )?
                .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::Match { value, declaration, arms } => {
                let mut incoming = Vec::with_capacity(arms.len());
                self.emit_match(value, *declaration, arms, expression.span, |builder, arm| {
                    let value = builder.expression(arm)?;
                    let predecessor = builder.current.ok_or(CfgLoweringError::NoOpenBlock)?;
                    incoming.push(CfgPhiInput { predecessor, value });
                    Ok(())
                })?;
                self.emit(expression.span, Some(expression.ty), CfgInstructionKind::Phi(incoming))?
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
            }
            TypedExprKind::Conditional {
                condition,
                then_value,
                else_value,
            } => self.conditional(expression, condition, then_value, else_value),
        }
    }

    fn literal(
        &mut self,
        expression: &TypedExpr,
        value: CfgLiteral,
    ) -> Result<CfgValue, CfgLoweringError> {
        self.emit(
            expression.span,
            Some(expression.ty),
            CfgInstructionKind::Literal(value),
        )?
        .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
    }

    fn short_circuit(
        &mut self,
        expression: &TypedExpr,
        operator: &str,
        left: &TypedExpr,
        right: &TypedExpr,
    ) -> Result<CfgValue, CfgLoweringError> {
        let left = self.expression(left)?;
        let right_block = self.new_block()?;
        let short_block = self.new_block()?;
        let merge = self.new_block()?;
        let is_and = operator == "&&";
        let (if_true, if_false) = if is_and {
            (right_block, short_block)
        } else {
            (short_block, right_block)
        };
        self.terminate(CfgTerminator::Branch {
            condition: left,
            if_true,
            if_false,
        })?;

        self.current = Some(right_block);
        let right = self.expression(right)?;
        let right_predecessor = self.current.ok_or(CfgLoweringError::NoOpenBlock)?;
        self.terminate(CfgTerminator::Jump(merge))?;

        self.current = Some(short_block);
        let short_value = self.literal(expression, CfgLiteral::Boolean(!is_and))?;
        let short_predecessor = self.current.ok_or(CfgLoweringError::NoOpenBlock)?;
        self.terminate(CfgTerminator::Jump(merge))?;

        self.current = Some(merge);
        self.emit(
            expression.span,
            Some(expression.ty),
            CfgInstructionKind::Phi(vec![
                CfgPhiInput {
                    predecessor: right_predecessor,
                    value: right,
                },
                CfgPhiInput {
                    predecessor: short_predecessor,
                    value: short_value,
                },
            ]),
        )?
        .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
    }

    fn optional_is_null(&mut self, optional: CfgValue, span: Span) -> Result<CfgValue, CfgLoweringError> {
        let null = self
            .emit(
                span,
                Some(optional.ty),
                CfgInstructionKind::Literal(CfgLiteral::Null),
            )?
            .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
        let bool_type = self
            .types
            .builtin(BuiltinType::Bool)
            .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
        self
            .emit(
                span,
                Some(bool_type),
                CfgInstructionKind::Binary {
                    operator: "==".to_owned(),
                    left: optional,
                    right: null,
                },
            )?
            .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
    }

    fn coalesce(
        &mut self,
        expression: &TypedExpr,
        left: &TypedExpr,
        right: &TypedExpr,
    ) -> Result<CfgValue, CfgLoweringError> {
        let optional = self.expression(left)?;
        let is_null = self.optional_is_null(optional, left.span)?;
        let missing = self.new_block()?;
        let present = self.new_block()?;
        let merge = self.new_block()?;
        self.terminate(CfgTerminator::Branch {
            condition: is_null,
            if_true: missing,
            if_false: present,
        })?;

        self.current = Some(present);
        let unwrapped = self
            .emit(
                expression.span,
                Some(expression.ty),
                CfgInstructionKind::OptionalUnwrap(optional),
            )?
            .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
        let present_predecessor = self.current.ok_or(CfgLoweringError::NoOpenBlock)?;
        self.terminate(CfgTerminator::Jump(merge))?;

        self.current = Some(missing);
        let fallback = self.expression(right)?;
        let missing_predecessor = self.current.ok_or(CfgLoweringError::NoOpenBlock)?;
        self.terminate(CfgTerminator::Jump(merge))?;

        self.current = Some(merge);
        self.emit(
            expression.span,
            Some(expression.ty),
            CfgInstructionKind::Phi(vec![
                CfgPhiInput {
                    predecessor: present_predecessor,
                    value: unwrapped,
                },
                CfgPhiInput {
                    predecessor: missing_predecessor,
                    value: fallback,
                },
            ]),
        )?
        .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
    }

    fn conditional(
        &mut self,
        expression: &TypedExpr,
        condition: &TypedExpr,
        then_value: &TypedExpr,
        else_value: &TypedExpr,
    ) -> Result<CfgValue, CfgLoweringError> {
        let condition = self.expression(condition)?;
        let then_block = self.new_block()?;
        let else_block = self.new_block()?;
        let merge = self.new_block()?;
        self.terminate(CfgTerminator::Branch {
            condition,
            if_true: then_block,
            if_false: else_block,
        })?;

        self.current = Some(then_block);
        let then_value = self.expression(then_value)?;
        let then_predecessor = self.current.ok_or(CfgLoweringError::NoOpenBlock)?;
        self.terminate(CfgTerminator::Jump(merge))?;

        self.current = Some(else_block);
        let else_value = self.expression(else_value)?;
        let else_predecessor = self.current.ok_or(CfgLoweringError::NoOpenBlock)?;
        self.terminate(CfgTerminator::Jump(merge))?;

        self.current = Some(merge);
        self.emit(
            expression.span,
            Some(expression.ty),
            CfgInstructionKind::Phi(vec![
                CfgPhiInput {
                    predecessor: then_predecessor,
                    value: then_value,
                },
                CfgPhiInput {
                    predecessor: else_predecessor,
                    value: else_value,
                },
            ]),
        )?
        .ok_or(CfgLoweringError::InvalidCheckedControlFlow)
    }

    fn finish_function(mut self, result: TypeId) -> Result<TypedCfgFunction, CfgLoweringError> {
        if let Some(block) = self.current {
            if matches!(
                self.types.get(result),
                Ok(TypeKind::Builtin(BuiltinType::Void))
            ) {
                self.terminate(CfgTerminator::Return(None))?;
            } else {
                return Err(CfgLoweringError::UnexpectedNonVoidFallthrough);
            }
            let _ = block;
        }
        self.finish_inner()
    }

    fn finish_initializer(mut self) -> Result<TypedCfgFunction, CfgLoweringError> {
        if self.current.is_some() {
            self.terminate(CfgTerminator::Return(None))?;
        }
        self.finish_inner()
    }

    fn finish_inner(mut self) -> Result<TypedCfgFunction, CfgLoweringError> {
        if self.current.is_some() {
            self.terminate(CfgTerminator::Return(None))?;
        }
        let entry = CfgBlockId(0);
        let blocks = self
            .blocks
            .into_iter()
            .enumerate()
            .map(|(index, block)| CfgBasicBlock {
                id: CfgBlockId(index),
                exception_target: block.exception_target,
                instructions: block.instructions,
                terminator: block.terminator.unwrap_or(CfgTerminator::Unreachable),
            })
            .collect();
        let local_count = self.local_slots.len();
        let slots = self.local_slots;
        let mut locals = self
            .locals
            .into_iter()
            .map(|(binding, ty)| {
                let slot = slots
                    .get(&binding)
                    .copied()
                    .ok_or(CfgLoweringError::InvalidCheckedControlFlow)?;
                Ok(CfgLocal { binding, slot, ty })
            })
            .collect::<Result<Vec<_>, CfgLoweringError>>()?;
        locals.sort_by_key(|local| local.binding);
        Ok(TypedCfgFunction {
            module: self.module,
            declaration: self.declaration,
            method: self.method,
            implementation_target: self.implementation_target,
            implementation_interface: self.implementation_interface,
            method_name: self.method_name,
            closure_code: self.closure_code,
            asynchronous: self.asynchronous,
            parameters: self.parameters,
            captures: self.captures,
            result: self.result,
            entry,
            locals,
            local_count,
            value_count: self.next_value,
            blocks,
        })
    }
}

impl<'checked, 'session> TypedProgram<'checked, 'session> {
    pub fn lower_to_cfg(&self) -> Result<TypedCfgProgram, CfgLoweringError> {
        lower_typed_hir(self)
    }
}

impl CfgBasicBlock {
    pub(crate) fn successors(&self) -> impl Iterator<Item = CfgBlockId> + '_ {
        self.terminator.successors().chain(self.exception_target)
    }
}

impl CfgTerminator {
    pub fn successors(&self) -> impl Iterator<Item = CfgBlockId> + '_ {
        let successors = match self {
            Self::Jump(target) => vec![*target],
            Self::Branch {
                if_true, if_false, ..
            } => vec![*if_true, *if_false],
            Self::ForEachArray { body, exit, .. } => vec![*body, *exit],
            Self::EnumMatch {
                targets, wildcard, ..
            } => targets
                .iter()
                .flatten()
                .copied()
                .chain(wildcard.iter().copied())
                .collect(),
            Self::Suspend { resume, cancel, .. } => vec![*resume, *cancel],
            Self::Catch(arms) => arms.iter().map(|arm| arm.target).collect(),
            Self::Return(_) | Self::Failure(_) | Self::Cancelled | Self::Unreachable => Vec::new(),
        };
        successors.into_iter()
    }
}

#[cfg(test)]
mod enum_payload_layout_tests {
    use super::index_enum_payload_layouts;
    use crate::module_graph::ModuleId;
    use crate::semantic::DeclarationId;
    use std::collections::HashMap;

    #[test]
    fn indexes_contiguous_enum_payloads_and_rejects_gaps() {
        crate::isolate_test!(
            indexes_contiguous_enum_payloads_and_rejects_gaps,
            __isolated_body_indexes_contiguous_enum_payloads_and_rejects_gaps
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_indexes_contiguous_enum_payloads_and_rejects_gaps() {
        let contiguous = DeclarationId {
            module: ModuleId::from_index(0),
            item_index: 3,
        };
        let gapped = DeclarationId {
            module: ModuleId::from_index(0),
            item_index: 4,
        };
        let payload_counts = HashMap::from([
            ((contiguous, 2), 1),
            ((contiguous, 0), 0),
            ((contiguous, 1), 2),
            ((gapped, 1), 1),
        ]);

        let layouts = index_enum_payload_layouts(&payload_counts);

        assert_eq!(
            layouts.get(&contiguous).map(AsRef::as_ref),
            Some(&[0, 2, 1][..])
        );
        assert!(!layouts.contains_key(&gapped));
    }
}
